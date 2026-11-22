#pragma once
#include <vector>
#include "core/tools/tool.hpp"

// A drag shorter than this (screen units, so it does not depend on zoom) makes
// no shape: a plain click draws nothing.
inline constexpr float kShapeMinDrag = 3.0f;

// Base of the line, rectangle and ellipse tools. While the pointer is down it
// keeps a live preview (a Stroke the canvas draws on top of the picture); the
// document is not touched until release, when the shape becomes ONE stroke, so
// undo and the file format need no change.
//
//   Shift  constrain (45-degree lines, squares, circles)
//   Alt    draw from the center
//
// The modifiers are read from every event, so the shape follows them while
// dragging, and the release event's modifiers decide the final shape. The brush
// is read at press time.
class ShapeTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        start_ = docPos;
        active_ = true;
        preview_.pts.clear();
        preview_.color = ctx.brush.strokeColor();
        preview_.width = ctx.brush.width;
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!active_)
            return;
        const bool had = !preview_.pts.empty();
        preview_.pts = shapePoints(start_, docPos, info.mods, kShapeMinDrag / ctx.pxScale);
        if (had || !preview_.pts.empty())
            ++rev_;
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!active_)
            return;
        std::vector<Point> pts = shapePoints(start_, docPos, info.mods, kShapeMinDrag / ctx.pxScale);
        const Rgba8 color = preview_.color;
        const float width = preview_.width;
        finish();
        if (!pts.empty())
            ctx.drawing.addStroke(Stroke{std::move(pts), color, width});
    }

    // The gesture is abandoned: nothing is added to the document.
    void cancel(ToolContext&) override
    {
        if (active_)
            finish();
    }

    const Stroke* preview() const override
    {
        return active_ && !preview_.pts.empty() ? &preview_ : nullptr;
    }
    unsigned previewRevision() const override { return rev_; }

protected:
    // The outline for a drag from `start` to `end` with these modifiers, or an
    // empty list when the shape is too small to keep (`minDist`, document units).
    virtual std::vector<Point> shapePoints(Point start, Point end, const PointerMods& mods,
                                           float minDist) const = 0;

private:
    void finish()
    {
        const bool had = !preview_.pts.empty();
        preview_.pts.clear();
        active_ = false;
        if (had)
            ++rev_;
    }

    Point start_;
    bool active_ = false;
    Stroke preview_;
    unsigned rev_ = 0;
};
