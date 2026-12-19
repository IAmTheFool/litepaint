#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/changed_region.hpp"
#include "core/document/artwork_snapshot.hpp"
#include "core/document/composite.hpp"
#include "core/document/edit_chunks.hpp"
#include "core/document/history.hpp"
#include "core/document/page_limits.hpp"
#include "core/document/paint_surface.hpp"
#include "core/document/pixel_delta.hpp"

// What a new page and the eraser are filled with. The picture is opaque.
inline constexpr Rgba8 kPageColor{255, 255, 255, 255};

// The document: layers of pixels, and the history of the edits made to them.
// The tools see ONE bitmap, the active layer's: bitmap() and pixels() are that layer, so every tool
// and the Painter work on layers without knowing it. What is shown, saved and picked is the layers put
// together (flat(), flatAt()).
//
// EDITS. Every change to the pixels happens inside an EDIT: beginEdit(), then writes (usually
// through a Painter), then commitEdit(), which is ONE undo step. The first write into
// each 128 x 128 square saves its old pixels (EditChunks); at commit the squares that really changed
// become a PixelDeltaCommand for the active layer. An edit that changed nothing records nothing and
// leaves revision() as it was. abortEdit() puts every pixel back (a cancelled shape).
//
// REVISION. Every change bumps revision(), so a view repaints by comparing revisions. WHERE it
// changed comes from takeChanged(): one box that holds every change since the last read.
//
// Artwork owns commands, so it can be moved but not copied.
class Artwork final : public PaintSurface
{
public:
    Artwork() : Artwork(static_cast<int>(kPageW), static_cast<int>(kPageH)) {}
    // A white picture of this size, clamped to 1..8192. May throw std::bad_alloc.
    Artwork(int width, int height) : page_(Bitmap(clampSize(width), clampSize(height), kPageColor)) { resetChunks(); }

    int width() const { return page_.bitmap().width(); }
    int height() const { return page_.bitmap().height(); }
    // The ACTIVE layer's pixels (what tools read and write).
    const Bitmap& bitmap() const { return page_.bitmap(); }

    // ---- layers (read here; changed by core/document/layer_ops.hpp) ----
    const std::vector<Layer>& layers() const { return page_.layers; }
    std::size_t layerCount() const { return page_.layers.size(); }
    std::size_t activeLayer() const { return page_.active; }
    // Changes on every layer change, picking one and undo/redo included: a layers panel compares it.
    unsigned layersRevision() const { return layersRevision_; }
    // The picture as seen: the visible layers put together (a copy).
    Bitmap flat() const { return layers::flatten(page_.layers); }
    Rgba8 flatAt(int x, int y) const { return layers::flatAt(page_.layers, x, y); }
    // Only the part inside `r` (clipped), as a bitmap of that size: what the canvas copies to the screen.
    Bitmap flatRegion(const IRect& r) const { return layers::flatRegion(page_.layers, r); }

    // Picks the layer the tools paint on (an edit in progress is committed first). Not an undo step and
    // revision() stays, so choosing a layer never makes the file dirty.
    bool setActiveLayer(std::size_t index)
    {
        if (index >= page_.layers.size())
            return false;
        commitEdit();
        if (index == page_.active)
            return true;
        page_.active = index;
        ++session_; // a painter on the old layer must not draw on the new one
        ++layersRevision_;
        return true;
    }

    // Runs `cmd` on the page as ONE undo step (an edit in progress is committed first): how the layer
    // operations (layer_ops.hpp) reach the page.
    void run(std::unique_ptr<Command> cmd)
    {
        commitEdit();
        const int w = width(), h = height();
        const IRect box = history_.execute(page_, std::move(cmd));
        ++session_;
        stepped(w, h, box);
    }

    // Replaces the bitmap of EVERY layer as one undo step: one per layer, all the same size (which may
    // differ from now). False, and nothing changes, when they do not fit or are what the layers hold.
    bool replaceAll(std::vector<Bitmap> after)
    {
        commitEdit();
        if (after.size() != page_.layers.size() || after.front().empty())
            return false;
        bool same = true;
        for (std::size_t i = 0; i < after.size(); ++i)
        {
            if (after[i].width() != after.front().width() || after[i].height() != after.front().height())
                return false;
            same = same && after[i] == page_.layers[i].bitmap;
        }
        if (same)
            return false;
        run(std::make_unique<ReplaceBitmapsCommand>(std::move(after)));
        return true;
    }

    // replaceAll with each new bitmap made by `fn(old bitmap, layer index)`: how a turn, a resize or a
    // new canvas size reaches every layer. Empty or unequal results refuse the whole step.
    template <class Fn>
    bool mapLayers(Fn&& fn)
    {
        commitEdit();
        std::vector<Bitmap> out;
        out.reserve(page_.layers.size());
        for (std::size_t i = 0; i < page_.layers.size(); ++i)
            out.push_back(fn(static_cast<const Bitmap&>(page_.layers[i].bitmap), i));
        return replaceAll(std::move(out));
    }
    unsigned revision() const { return revision_; }
    bool editOpen() const { return open_; }
    // Neither works while an edit runs: the edit is not a step yet.
    bool canUndo() const { return !open_ && history_.canUndo(); }
    bool canRedo() const { return !open_ && history_.canRedo(); }
    const History& history() const { return history_; }

    // A copy of the picture right now, for work on another thread (saving). An edit
    // in progress is included, as it is on the page.
    // `withLayers` also copies the layers (for a format that keeps them).
    ArtworkSnapshot snapshot(bool withLayers = false) const
    {
        const Layer& only = page_.layers.front();
        const bool plain = page_.layers.size() == 1 && only.visible && only.opacity == 255;
        return ArtworkSnapshot{plain ? only.bitmap : flat(), revision_, withLayers ? page_.layers : std::vector<Layer>{}};
    }

    // The region that changed since the last call, and forgets it. For ONE reader
    // (the canvas); a picture nobody reads keeps only one growing box.
    ChangedRegion takeChanged() { return std::exchange(changed_, ChangedRegion{}); }

    // ---- editing ----

    // Starts an edit (one already open is committed first). Redo steps are discarded when the edit
    // becomes a step, not now, so a click that draws nothing does not lose them.
    void beginEdit()
    {
        commitEdit();
        open_ = true;
        ++session_;
        beginRevision_ = revision_;
    }

    // Saves the pixels of `r` (clipped) the first time an edit reaches each square, so it can be
    // undone. Call it BEFORE writing there. Does nothing when no edit is open.
    void touch(const IRect& r)
    {
        if (open_)
            chunks_.touch(page_.bitmap(), r);
    }

    // Says the pixels of `r` were written: bumps the revision, adds the box to the changed region.
    void changed(const IRect& r)
    {
        const IRect c = page_.bitmap().bounds().intersect(r);
        if (c.empty())
            return;
        changed_.add(c);
        ++revision_;
    }

    // The pixels, to be written between touch(r) and changed(r) of the same box
    // (a Painter does both). Writing outside an edit would not be undoable.
    Bitmap& pixels() override { return page_.bitmap(); }

    // Ends the edit as one undo step: the squares that differ from the start. Nothing is recorded (and
    // revision() goes back) when nothing differs. Does nothing when no edit is open.
    void commitEdit()
    {
        if (!open_)
            return;
        open_ = false;
        std::vector<ChunkDelta> deltas = chunks_.take(page_.bitmap());
        if (deltas.empty())
        {
            revision_ = beginRevision_;
            return;
        }
        history_.record(std::make_unique<PixelDeltaCommand>(std::move(deltas), page_.active));
    }

    // Ends the edit and puts every pixel back as it was. Nothing is recorded.
    void abortEdit()
    {
        if (!open_)
            return;
        open_ = false;
        chunks_.putBack(page_.bitmap(), changed_);
        revision_ = beginRevision_;
    }

    // Fills the whole picture with `with` (the page color, or transparent), as one undo step. Not an edit
    // (no step, same revision) when it is all that color already. An edit in progress
    // is committed first.
    void clear(Rgba8 with = kPageColor)
    {
        beginEdit();
        // Square by square, and only the squares that are not already blank, so clearing a
        // picture that is mostly white costs what is on it.
        for (int y = 0; y < page_.bitmap().height(); y += kChunkSize)
            for (int x = 0; x < page_.bitmap().width(); x += kChunkSize)
            {
                const IRect sq = page_.bitmap().bounds().intersect(IRect{x, y, x + kChunkSize, y + kChunkSize});
                const std::optional<Rgba8> blank = page_.bitmap().uniform(sq);
                if (blank && *blank == with)
                    continue;
                touch(sq);
                page_.bitmap().fillRect(sq, with);
                changed(sq);
            }
        commitEdit();
    }

    // ---- replacing the document (New, Open): a fresh history ----

    // A new picture of this size (clamped to 1..8192), white unless `fill` says otherwise. Unchanged when memory
    // for it cannot be had (std::bad_alloc is thrown).
    void reset(int width, int height, Rgba8 fill = kPageColor) { setBitmap(Bitmap(clampSize(width), clampSize(height), fill)); }

    // Makes `layers` (bottom first, 1 to kMaxLayers, one size) the picture, `active` the lit one: an open edit
    // is dropped, painters stop, the history starts again. False, and nothing changes, when they do not fit.
    bool setLayers(std::vector<Layer> layers, std::size_t active)
    {
        if (layers.empty() || layers.size() > kMaxLayers || layers.front().bitmap.empty())
            return false;
        for (const Layer& l : layers)
            if (l.bitmap.bounds() != layers.front().bitmap.bounds())
                return false;
        page_.layers = std::move(layers);
        page_.active = std::min(active, page_.layers.size() - 1);
        history_.reset();
        open_ = false;
        ++session_;
        ++layersRevision_;
        resetChunks();
        changed_.addAll();
        ++revision_;
        return true;
    }

    // Makes `bitmap` the picture, as one layer. An empty bitmap is refused (nothing changes).
    void setBitmap(Bitmap bitmap)
    {
        std::vector<Layer> one;
        one.push_back(Layer{std::move(bitmap), "Background"});
        setLayers(std::move(one), 0);
    }

    bool undo() { return replay(canUndo(), [&] { return history_.undo(page_); }); }
    bool redo() { return replay(canRedo(), [&] { return history_.redo(page_); }); }

    // ---- PaintSurface: what a Painter uses ----
    bool accepting() const override { return open_; }
    std::uint64_t session() const override { return session_; }
    void willWrite(const IRect& r) override { touch(r); }
    void wrote(const IRect& r) override { changed(r); }

private:
    template <class Step>
    bool replay(bool can, Step&& step)
    {
        if (!can)
            return false;
        const int w = width(), h = height();
        if (const std::optional<IRect> box = step())
            stepped(w, h, *box);
        return true;
    }

    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }

    // After a history step: a new size needs new squares and a full repaint.
    void stepped(int oldWidth, int oldHeight, const IRect& box)
    {
        ++layersRevision_;
        if (width() == oldWidth && height() == oldHeight)
            return changed(box);
        ++session_;
        resetChunks();
        changed_.addAll();
        ++revision_;
    }

    void resetChunks() { chunks_.reset(page_.bitmap().width(), page_.bitmap().height()); }

    Page page_;
    History history_;
    bool open_ = false;
    unsigned revision_ = 0, beginRevision_ = 0, layersRevision_ = 0;
    std::uint64_t session_ = 0;
    ChangedRegion changed_;
    EditChunks chunks_;
};
