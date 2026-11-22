#pragma once
#include <algorithm>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/stroke.hpp"

// The default page size (US Letter at 96 dpi), in document units. Strokes are
// stored in document units, so a saved file is independent of zoom and display
// scale. The actual size belongs to each Drawing (width(), height()).
inline constexpr float kPageW = 816.0f;
inline constexpr float kPageH = 1056.0f;

// The page may be any whole number of document units from 1 to 8192.
inline constexpr int kMinPageSize = 1;
inline constexpr int kMaxPageSize = 8192;

// The colour of the page. The eraser paints with it unti we adds real
// transparency.
inline constexpr Rgba8 kPageColor{255, 255, 255, 255};

// The picture: an ordered list of strokes plus undo/redo.
//
// Every change bumps revision(), so a view can repaint by comparing revisions
// instead of every handler remembering to set a dirty flag.
class Drawing
{
public:
    const std::vector<Stroke>& strokes() const { return strokes_; }
    int width() const { return width_; }   // page size, document units
    int height() const { return height_; }
    unsigned revision() const { return revision_; }
    bool strokeOpen() const { return open_; }
    bool canUndo() const { return !open_ && !strokes_.empty(); }
    bool canRedo() const { return !open_ && !redo_.empty(); }

    // Starts a new stroke at `p`. A new stroke discards the redo history.
    void beginStroke(Point p, Rgba8 color, float width)
    {
        redo_.clear();
        strokes_.push_back(Stroke{{p}, color, width});
        open_ = true;
        touch();
    }

    // Appends `p` to the open stroke, skipping points closer than `minDist`
    // (document units) to the previous one. Returns true if a point was added.
    bool extendStroke(Point p, float minDist)
    {
        if (!open_ || strokes_.empty())
            return false;
        auto& pts = strokes_.back().pts;
        if (!pts.empty())
        {
            const float dx = p.x - pts.back().x, dy = p.y - pts.back().y;
            if (dx * dx + dy * dy < minDist * minDist)
                return false;
        }
        pts.push_back(p);
        touch();
        return true;
    }

    void endStroke() { open_ = false; }

    // Adds a finished stroke in one step (the shape tools use this): one undo
    // step, redo history discarded, no stroke left open.
    void addStroke(Stroke stroke)
    {
        redo_.clear();
        strokes_.push_back(std::move(stroke));
        open_ = false;
        touch();
    }

    // Not undoable; it also discards the redo history.
    void clear()
    {
        strokes_.clear();
        redo_.clear();
        open_ = false;
        touch();
    }

    // Replaces the whole picture (used by Open); the page size is kept.
    void setStrokes(std::vector<Stroke> strokes)
    {
        strokes_ = std::move(strokes);
        redo_.clear();
        open_ = false;
        touch();
    }

    // Replaces the whole document, picture and page size (used by Open).
    void setDocument(std::vector<Stroke> strokes, int width, int height)
    {
        strokes_ = std::move(strokes);
        redo_.clear();
        open_ = false;
        width_ = clampSize(width);
        height_ = clampSize(height);
        touch();
    }

    // A new empty page of this size: no strokes and no undo history. Sizes are
    // clamped to 1..8192.
    void reset(int width, int height) { setDocument({}, width, height); }

    // Changes the page size and keeps every stroke (strokes outside a smaller
    // page are kept but not shown). Not undoable. Does nothing, and does not
    // bump the revision, when the size is already this.
    void setSize(int width, int height)
    {
        width = clampSize(width);
        height = clampSize(height);
        if (width == width_ && height == height_)
            return;
        width_ = width;
        height_ = height;
        touch();
    }

    bool undo()
    {
        if (!canUndo())
            return false;
        redo_.push_back(std::move(strokes_.back()));
        strokes_.pop_back();
        touch();
        return true;
    }

    bool redo()
    {
        if (!canRedo())
            return false;
        strokes_.push_back(std::move(redo_.back()));
        redo_.pop_back();
        touch();
        return true;
    }

private:
    static int clampSize(int v) { return std::clamp(v, kMinPageSize, kMaxPageSize); }
    void touch() { ++revision_; }

    std::vector<Stroke> strokes_;
    std::vector<Stroke> redo_;
    int width_ = static_cast<int>(kPageW);
    int height_ = static_cast<int>(kPageH);
    bool open_ = false;
    unsigned revision_ = 0;
};
