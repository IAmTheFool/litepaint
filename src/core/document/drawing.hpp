#pragma once
#include <utility>
#include <vector>
#include "core/document/stroke.hpp"

// The page size, in document units. Strokes are stored in these units, so a
// saved file is independent of zoom and display scale.
inline constexpr float kPageW = 816.0f;
inline constexpr float kPageH = 1056.0f;

// The picture: an ordered list of strokes plus undo/redo.
//
// Every change bumps revision(), so a view can repaint by comparing revisions
// instead of every handler remembering to set a dirty flag.
class Drawing
{
public:
    const std::vector<Stroke>& strokes() const { return strokes_; }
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

    // Not undoable; it also discards the redo history.
    void clear()
    {
        strokes_.clear();
        redo_.clear();
        open_ = false;
        touch();
    }

    // Replaces the whole picture (used by Open).
    void setStrokes(std::vector<Stroke> strokes)
    {
        strokes_ = std::move(strokes);
        redo_.clear();
        open_ = false;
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
    void touch() { ++revision_; }

    std::vector<Stroke> strokes_;
    std::vector<Stroke> redo_;
    bool open_ = false;
    unsigned revision_ = 0;
};
