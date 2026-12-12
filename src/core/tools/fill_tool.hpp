#pragma once
#include "core/document/painter.hpp"
#include "core/raster/flood_fill.hpp"
#include "core/raster/lines.hpp"
#include "core/tools/tool.hpp"

// Paint's "Fill with color": a click floods the contiguous region of EXACTLY the
// clicked pixel's color with Color 1 (left button) or Color 2 (right button).
// Fully opaque; the brush's size and opacity do not apply. A click outside the
// picture, or on a region that already has the fill color, is no edit at all (no
// undo step, the revision does not move). The fill is one edit: one undo step.
//
// It runs on the UI thread, in one call (Phase 10 moves big fills to a worker).
class FillTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        const int x = raster::pixelOf(docPos.x), y = raster::pixelOf(docPos.y);
        const Bitmap& bm = ctx.art.bitmap();
        if (ctx.art.editOpen() || !bm.contains(x, y))
            return;
        Rgba8 color = ctx.color;
        color.a = 255;
        if (bm.at(x, y) == color)
            return; // nothing would change
        ctx.art.beginEdit();
        Painter painter(ctx.art, color);
        painter.draw([&](Painter& sink) { raster::floodFill(ctx.art.bitmap(), x, y, sink); });
        ctx.art.commitEdit();
    }

    // The whole job is done at the press.
    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}
};
