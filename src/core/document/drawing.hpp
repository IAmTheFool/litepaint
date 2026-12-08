#pragma once
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/changed_region.hpp"
#include "core/document/history.hpp"
#include "core/document/stroke.hpp"

// The default page size (US Letter at 96 dpi), in document units. Strokes are
// stored in document units, so a saved file is independent of zoom and display
// scale. The actual size belongs to each Drawing (width(), height()).
inline constexpr float kPageW = 816.0f;
inline constexpr float kPageH = 1056.0f;

// The page may be any whole number of document units from 1 to 8192.
inline constexpr int kMinPageSize = 1;
inline constexpr int kMaxPageSize = 8192;

// The colour of the page. Erase strokes are painted with it until the canvas
// can make real transparency.
inline constexpr Rgba8 kPageColor{255, 255, 255, 255};

// The picture as it was at one moment: the strokes, the page size and the
// revision they had. A plain value that owns everything it holds, so a worker
// thread can read it while the user keeps drawing (see Drawing::snapshot).
struct DrawingSnapshot
{
    Page page;
    unsigned revision = 0;
};

// The picture: an ordered list of strokes, a page size and the history of the
// edits made to them.
//
// Every change bumps revision(), so a view can repaint by comparing revisions
// instead of every handler remembering to set a dirty flag. A view that keeps
// its pixels between paints asks WHERE with takeChanged(): a drawn stroke
// reports just its box, anything bigger (undo, clear, a new page) reports "all".
//
// Edits go through the history (core/document/history.hpp): drawing a stroke,
// addStroke(), clear() and setSize() are each ONE undo step. Replacing the whole
// document (setDocument, setStrokes, reset: New and Open) starts a fresh history.
// Drawing owns commands, so it can be moved but not copied.
class Drawing
{
public:
    Drawing()
    {
        page_.width = static_cast<int>(kPageW);
        page_.height = static_cast<int>(kPageH);
    }

    const std::vector<Stroke>& strokes() const { return page_.strokes; }
    int width() const { return page_.width; }   // page size, document units
    int height() const { return page_.height; }
    unsigned revision() const { return revision_; }
    bool strokeOpen() const { return open_; }
    bool canUndo() const { return !open_ && history_.canUndo(); }
    bool canRedo() const { return !open_ && history_.canRedo(); }

    // A copy of the picture right now, for work on another thread (saving).
    // The copy shares nothing with the drawing, and `revision` says which state
    // it is, so whoever uses it can tell later whether the drawing moved on. A
    // stroke still being drawn is included, as it is on the page. Costs a copy
    // of every point: far less than writing them out (about 3 ms for a million).
    DrawingSnapshot snapshot() const { return DrawingSnapshot{page_, revision_}; }

    // The region that changed since the last call, in document units, and
    // forgets it. Meant for ONE reader (the canvas); a drawing nobody reads
    // keeps only one growing box, so it costs nothing to leave unread.
    ChangedRegion takeChanged() { return std::exchange(changed_, ChangedRegion{}); }

    // Starts a new stroke at `p`. A new stroke discards the redo history. The
    // stroke is on the page at once (so it shows while it is drawn) but is not
    // one undo step until endStroke().
    void beginStroke(Point p, Rgba8 color, float width, StrokeMode mode = StrokeMode::Normal)
    {
        endStroke();
        history_.discardRedo();
        page_.strokes.push_back(Stroke{{p}, color, width, mode});
        open_ = true;
        markStroke(page_.strokes.back(), 0);
        touch();
    }

    // Appends `p` to the open stroke, skipping points closer than `minDist`
    // (document units) to the previous one. Returns true if a point was added.
    bool extendStroke(Point p, float minDist)
    {
        if (!open_ || page_.strokes.empty())
            return false;
        auto& pts = page_.strokes.back().pts;
        if (!pts.empty())
        {
            const float dx = p.x - pts.back().x, dy = p.y - pts.back().y;
            if (dx * dx + dy * dy < minDist * minDist)
                return false;
        }
        pts.push_back(p);
        // Smoothing makes the last segment depend on the last three points, so
        // those are what may look different now.
        markStroke(page_.strokes.back(), pts.size() >= 3 ? pts.size() - 3 : 0);
        touch();
        return true;
    }

    // Closes the open stroke and records it as one undo step. Does nothing when
    // no stroke is open.
    void endStroke()
    {
        if (!open_)
            return;
        open_ = false;
        history_.record(std::make_unique<AddStrokeCommand>());
    }

    // Adds a finished stroke in one step (the shape tools use this): one undo
    // step, redo history discarded, no stroke left open.
    void addStroke(Stroke stroke)
    {
        endStroke();
        markStroke(stroke, 0);
        history_.execute(page_, std::make_unique<AddStrokeCommand>(std::move(stroke)));
        touch();
    }

    // Removes every stroke, as one undo step. Does nothing (no step, no new
    // revision) when the page is already empty. A stroke being drawn is closed
    // first, so it is cleared with the rest and the tool's later moves add
    // nothing.
    void clear()
    {
        endStroke();
        if (page_.strokes.empty())
            return;
        history_.execute(page_, std::make_unique<ClearCommand>());
        changed_.addAll();
        touch();
    }

    // Replaces the whole picture (used by Open); the page size is kept. Starts a
    // fresh history.
    void setStrokes(std::vector<Stroke> strokes)
    {
        page_.strokes = std::move(strokes);
        history_.reset();
        open_ = false;
        changed_.addAll();
        touch();
    }

    // Replaces the whole document, picture and page size (used by Open and New).
    // Starts a fresh history.
    void setDocument(std::vector<Stroke> strokes, int width, int height)
    {
        page_.strokes = std::move(strokes);
        page_.width = clampSize(width);
        page_.height = clampSize(height);
        history_.reset();
        open_ = false;
        changed_.addAll();
        touch();
    }

    // A new empty page of this size: no strokes and no undo history. Sizes are
    // clamped to 1..8192.
    void reset(int width, int height) { setDocument({}, width, height); }

    // Changes the page size and keeps every stroke (strokes outside a smaller
    // page are kept but not shown), as one undo step. Does nothing, and does not
    // bump the revision, when the size is already this.
    //
    // Undo and redo can change the size too, so whoever shows the page must
    // follow it: go through AppState::undo()/redo(), which re-sync the viewport.
    void setSize(int width, int height)
    {
        width = clampSize(width);
        height = clampSize(height);
        if (width == page_.width && height == page_.height)
            return;
        endStroke();
        history_.execute(page_, std::make_unique<ResizeCommand>(page_.width, page_.height, width, height));
        changed_.addAll();
        touch();
    }

    bool undo()
    {
        if (!canUndo())
            return false;
        history_.undo(page_);
        changed_.addAll();
        touch();
        return true;
    }

    bool redo()
    {
        if (!canRedo())
            return false;
        history_.redo(page_);
        changed_.addAll();
        touch();
        return true;
    }

private:
    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }
    void touch() { ++revision_; }

    // Notes that pts[first..] of `st` changed. Grown by half the width: the
    // round caps and joins reach that far past the points.
    void markStroke(const Stroke& st, std::size_t first)
    {
        if (auto b = pointsBounds(st.pts, first, st.width / 2.0f))
            changed_.add(*b);
    }

    Page page_;
    History history_;
    bool open_ = false;
    unsigned revision_ = 0;
    ChangedRegion changed_;
};
