#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/changed_region.hpp"
#include "core/document/history.hpp"
#include "core/document/paint_surface.hpp"
#include "core/document/pixel_delta.hpp"

// The default picture size (US Letter at 96 dpi), in pixels.
inline constexpr float kPageW = 816.0f;
inline constexpr float kPageH = 1056.0f;

// The picture may be any whole number of pixels from 1 to 8192 on a side. (8192 x
// 8192 is 268 MB of pixels: with the texture's copy and the undo steps, about three
// times that. Lower this if that is too much.)
inline constexpr int kMinPageSize = 1;
inline constexpr int kMaxPageSize = 8192;

// What a new page and the eraser are filled with. The picture is opaque.
inline constexpr Rgba8 kPageColor{255, 255, 255, 255};

// The picture as it was at one moment, and the revision it had. A plain value that
// owns its pixels, so a worker thread can write it out while the user keeps
// drawing (see Artwork::snapshot).
struct ArtworkSnapshot
{
    Bitmap bitmap;
    unsigned revision = 0;
};

// The document: a bitmap, and the history of the edits made to it.
//
// EDITS. Every change to the pixels happens inside an EDIT: beginEdit(), then
// writes (usually through a Painter), then commitEdit(), which is ONE undo step.
// While an edit runs, the first write into each 128 x 128 square
// saves that square's old pixels (willWrite / touch); at commit the squares whose
// pixels really changed become a PixelDeltaCommand with their before and after, so
// a stroke costs memory only for the squares it crossed. An edit that changed
// nothing records nothing and leaves revision() as it was. abortEdit() puts every
// pixel back (a cancelled shape).
//
// REVISION. Every change bumps revision(), so a view can repaint by comparing
// revisions instead of every handler setting a dirty flag. WHERE it changed comes
// from takeChanged(): one box that holds every change since the last read, never
// smaller than what changed. Only a view reads it.
//
// Artwork owns commands, so it can be moved but not copied.
class Artwork final : public PaintSurface
{
public:
    Artwork() : Artwork(static_cast<int>(kPageW), static_cast<int>(kPageH)) {}
    // A white picture of this size, clamped to 1..8192. May throw std::bad_alloc.
    Artwork(int width, int height) : page_{Bitmap(clampSize(width), clampSize(height), kPageColor)} { resetChunks(); }

    int width() const { return page_.bitmap.width(); }
    int height() const { return page_.bitmap.height(); }
    const Bitmap& bitmap() const { return page_.bitmap; }
    unsigned revision() const { return revision_; }
    bool editOpen() const { return open_; }
    // Neither works while an edit runs: the edit is not a step yet.
    bool canUndo() const { return !open_ && history_.canUndo(); }
    bool canRedo() const { return !open_ && history_.canRedo(); }
    const History& history() const { return history_; }

    // A copy of the picture right now, for work on another thread (saving). An edit
    // in progress is included, as it is on the page.
    ArtworkSnapshot snapshot() const { return ArtworkSnapshot{page_.bitmap, revision_}; }

    // The region that changed since the last call, and forgets it. For ONE reader
    // (the canvas); a picture nobody reads keeps only one growing box.
    ChangedRegion takeChanged() { return std::exchange(changed_, ChangedRegion{}); }

    // ---- editing ----

    // Starts an edit. An edit already open is committed first. The redo steps are
    // discarded when the edit becomes a step, not now, so a click that draws nothing
    // does not lose them.
    void beginEdit()
    {
        commitEdit();
        open_ = true;
        ++session_;
        beginRevision_ = revision_;
    }

    // Saves the pixels of `r` (clipped to the picture) the first time an edit
    // reaches each square, so the edit can be undone. Call it BEFORE writing there.
    // Does nothing when no edit is open.
    void touch(const IRect& r)
    {
        if (!open_)
            return;
        const IRect c = page_.bitmap.bounds().intersect(r);
        if (c.empty())
            return;
        for (int cy = c.y0 / kChunkSize; cy <= (c.y1 - 1) / kChunkSize; ++cy)
            for (int cx = c.x0 / kChunkSize; cx <= (c.x1 - 1) / kChunkSize; ++cx)
            {
                int& slot = slot_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(cx)];
                if (slot >= 0)
                    continue;
                const IRect sq = squareRect(cx, cy);
                slot = static_cast<int>(saved_.size());
                saved_.push_back(Saved{sq, page_.bitmap.extract(sq)});
            }
    }

    // Says the pixels of `r` were written: bumps the revision and adds the box to
    // the changed region. Call it with the box you wrote (no bigger than needed).
    void changed(const IRect& r)
    {
        const IRect c = page_.bitmap.bounds().intersect(r);
        if (c.empty())
            return;
        changed_.add(c);
        ++revision_;
    }

    // The pixels, to be written between touch(r) and changed(r) of the same box
    // (a Painter does both). Writing outside an edit would not be undoable.
    Bitmap& pixels() override { return page_.bitmap; }

    // Ends the edit as one undo step: the squares whose pixels differ from what
    // they were at the start. Nothing is recorded (and revision() goes back to what
    // it was) when nothing differs. Does nothing when no edit is open.
    void commitEdit()
    {
        if (!open_)
            return;
        open_ = false;
        std::vector<ChunkDelta> deltas;
        for (Saved& s : saved_)
        {
            Bitmap after = page_.bitmap.extract(s.rect);
            if (!(after == s.before))
                deltas.push_back(ChunkDelta{s.rect, PixelBlock(std::move(s.before)), PixelBlock(std::move(after))});
        }
        releaseSaved();
        if (deltas.empty())
        {
            revision_ = beginRevision_;
            return;
        }
        history_.record(std::make_unique<PixelDeltaCommand>(std::move(deltas)));
    }

    // Ends the edit and puts every pixel back as it was. Nothing is recorded.
    void abortEdit()
    {
        if (!open_)
            return;
        open_ = false;
        for (const Saved& s : saved_)
        {
            page_.bitmap.blit(s.before, s.rect.x0, s.rect.y0);
            changed_.add(s.rect);
        }
        releaseSaved();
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
        for (int y = 0; y < page_.bitmap.height(); y += kChunkSize)
            for (int x = 0; x < page_.bitmap.width(); x += kChunkSize)
            {
                const IRect sq = page_.bitmap.bounds().intersect(IRect{x, y, x + kChunkSize, y + kChunkSize});
                const std::optional<Rgba8> blank = page_.bitmap.uniform(sq);
                if (blank && *blank == with)
                    continue;
                touch(sq);
                page_.bitmap.fillRect(sq, with);
                changed(sq);
            }
        commitEdit();
    }

    // ---- replacing the document (New, Open): a fresh history ----

    // A new picture of this size (clamped to 1..8192), white unless `fill` says otherwise. Unchanged when memory
    // for it cannot be had (std::bad_alloc is thrown).
    void reset(int width, int height, Rgba8 fill = kPageColor) { setBitmap(Bitmap(clampSize(width), clampSize(height), fill)); }

    // Makes `bitmap` the picture. An open edit is dropped, painters stop, the
    // history starts again, and the whole picture counts as changed. An empty bitmap
    // is refused (nothing changes).
    void setBitmap(Bitmap bitmap)
    {
        if (bitmap.empty())
            return;
        page_.bitmap = std::move(bitmap);
        history_.reset();
        open_ = false;
        ++session_;
        resetChunks();
        changed_.addAll();
        ++revision_;
    }

    // Makes `bitmap` the picture as one undo step (the size may differ).
    void replaceBitmap(Bitmap bitmap)
    {
        commitEdit();
        if (bitmap.empty() || bitmap == page_.bitmap)
            return;
        const int w = width(), h = height();
        history_.execute(page_, std::make_unique<ReplaceBitmapCommand>(std::move(bitmap)));
        stepped(w, h, page_.bitmap.bounds());
    }

    bool undo()
    {
        if (!canUndo())
            return false;
        const int w = width(), h = height();
        if (const std::optional<IRect> box = history_.undo(page_))
            stepped(w, h, *box);
        return true;
    }

    bool redo()
    {
        if (!canRedo())
            return false;
        const int w = width(), h = height();
        if (const std::optional<IRect> box = history_.redo(page_))
            stepped(w, h, *box);
        return true;
    }

    // ---- PaintSurface: what a Painter uses ----
    bool accepting() const override { return open_; }
    std::uint64_t session() const override { return session_; }
    void willWrite(const IRect& r) override { touch(r); }
    void wrote(const IRect& r) override { changed(r); }

private:
    struct Saved
    {
        IRect rect;
        Bitmap before;
    };

    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }

    IRect squareRect(int cx, int cy) const
    {
        return page_.bitmap.bounds().intersect(
            IRect{cx * kChunkSize, cy * kChunkSize, (cx + 1) * kChunkSize, (cy + 1) * kChunkSize});
    }

    // After a history step: a new size needs new squares and a full repaint.
    void stepped(int oldWidth, int oldHeight, const IRect& box)
    {
        if (width() == oldWidth && height() == oldHeight)
            return changed(box);
        ++session_;
        resetChunks();
        changed_.addAll();
        ++revision_;
    }

    void resetChunks()
    {
        cols_ = (page_.bitmap.width() + kChunkSize - 1) / kChunkSize;
        const int rows = (page_.bitmap.height() + kChunkSize - 1) / kChunkSize;
        slot_.assign(static_cast<std::size_t>(cols_) * static_cast<std::size_t>(rows), -1);
        saved_.clear();
    }

    void releaseSaved()
    {
        for (const Saved& s : saved_)
            slot_[static_cast<std::size_t>(s.rect.y0 / kChunkSize) * static_cast<std::size_t>(cols_) +
                  static_cast<std::size_t>(s.rect.x0 / kChunkSize)] = -1;
        saved_.clear();
    }

    Page page_;
    History history_;
    bool open_ = false;
    unsigned revision_ = 0, beginRevision_ = 0;
    std::uint64_t session_ = 0;
    ChangedRegion changed_;
    int cols_ = 0;
    std::vector<int> slot_;   // per square: index into saved_, or -1 when not saved in this edit
    std::vector<Saved> saved_; // the old pixels of the squares this edit reached
};
