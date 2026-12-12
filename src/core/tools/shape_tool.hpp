#pragma once
#include <cmath>
#include <optional>
#include "core/document/painter.hpp"
#include "core/raster/lines.hpp"
#include "core/raster/stamp.hpp"
#include "core/tools/shape_style.hpp"
#include "core/tools/tool.hpp"

// Base of the line and box-shape tools. The shape is painted on the
// picture while the pointer is down, inside one edit: each move takes the shape
// off again (Painter::restoreAll puts back the pixels it covered) and paints the
// new one, so what is on screen is exactly what a release will keep, and nothing
// else needs repainting. The release paints the final shape and ends the edit: ONE
// undo step. A cancel puts every pixel back.
//
//   Shift  constrain (45-degree lines, squares, circles)
//   Alt    draw from the center
//
// The modifiers are read from every event, so the shape follows them while
// dragging, and the release event's modifiers decide the final shape. The brush is
// read at press time. A shape too small to keep (a click) paints nothing, and a
// gesture that painted nothing is not an edit: no undo step, the document is not
// changed.
class ShapeTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        abandon();
        start_ = docPos;
        artwork_ = &ctx.art;
        ctx.art.beginEdit();
        // Two painters, one per color. The fill is painted first and the outline over
        // it, so they are taken off again in the opposite order.
        fill_.emplace(ctx.art, ctx.brush.strokeColor(ctx.altColor));
        painter_.emplace(ctx.art, ctx.brush.strokeColor(ctx.color));
        style_.options = ctx.shapes;
        style_.width = ctx.brush.width;
        style_.smooth = ctx.smoothEdges;
        style_.stamp = raster::Stamp::round(static_cast<int>(std::lround(ctx.brush.width)));
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (live())
            show(ctx, docPos, info);
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        if (!painter_)
            return;
        if (live())
        {
            show(ctx, docPos, info);
            artwork_->commitEdit();
        }
        release();
    }

    // The gesture is abandoned: every pixel goes back, nothing is recorded.
    void cancel(ToolContext&) override { abandon(); }

protected:
    // Paints the shape of a drag from `start` to `end` and returns true, or paints
    // nothing and returns false when it is too small to keep (`minDist`, document units).
    virtual bool paintShape(Painter& painter, const ShapeStyle& style, Point start, Point end,
                            const PointerMods& mods, float minDist) const = 0;

    // Paints what goes UNDER the outline, in the other color. Nothing by default.
    virtual void paintInside(Painter&, const ShapeStyle&, Point, Point, const PointerMods&, float) const {}

private:
    bool live() const { return painter_ && painter_->alive(); }

    void show(const ToolContext& ctx, Point end, const PointerInfo& info)
    {
        if (!painter_ || !fill_)
            return;
        Painter& painter = *painter_;
        painter.restoreAll();
        fill_->restoreAll();
        paintInside(*fill_, style_, start_, end, info.mods, kShapeMinDrag / ctx.pxScale);
        paintShape(painter, style_, start_, end, info.mods, kShapeMinDrag / ctx.pxScale);
    }

    void abandon()
    {
        if (painter_ && painter_->alive())
            artwork_->abortEdit();
        release();
    }

    void release()
    {
        painter_.reset();
        fill_.reset();
    }

    Point start_;
    Artwork* artwork_ = nullptr;
    std::optional<Painter> painter_; // the outline, in the pressing button's color
    std::optional<Painter> fill_;    // the inside, in the other color
    ShapeStyle style_;
};
