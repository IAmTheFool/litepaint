#pragma once
#include <cmath>
#include <optional>
#include "core/document/painter.hpp"
#include "core/raster/lines.hpp"
#include "core/raster/stamp.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/tool.hpp"

// Paint's Pencil: one pixel wide, hard-edged, fully opaque, in the color of the
// button that draws (Color 1 left, Color 2 right). The brush's size, opacity and
// the smoothing flag do not apply: a pencil line is exactly a Bresenham line.
//
// Shift held AT THE PRESS draws a straight line from the press point to the
// pointer, snapped to the nearest 45 degrees, redrawn as the pointer moves (the
// way a shape is previewed: the pixels it covered are taken off first). Without
// Shift the gesture is freehand. A gesture is ONE edit, so one undo step; a click
// leaves one pixel. A cancelled gesture keeps what it drew, like the pen.
class PencilTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        finish();
        artwork_ = &ctx.art;
        ctx.art.beginEdit();
        Rgba8 color = ctx.color;
        color.a = 255;
        painter_.emplace(ctx.art, color);
        straight_ = info.mods.shift;
        start_ = last_ = docPos;
        line(start_, start_);
    }

    void pointerMove(ToolContext&, Point docPos, const PointerInfo&) override { follow(docPos); }

    void pointerUp(ToolContext&, Point docPos, const PointerInfo&) override
    {
        follow(docPos);
        finish();
    }

    void cancel(ToolContext&) override { finish(); }

    bool usesColor() const override { return true; }

private:
    void follow(Point p)
    {
        if (!painter_ || !painter_->alive())
            return;
        if (straight_)
        {
            painter_->restoreAll();
            line(start_, shape::constrainLine(start_, p));
        }
        else
        {
            line(last_, p);
            last_ = p;
        }
    }

    void line(Point a, Point b)
    {
        if (!painter_)
            return;
        static const raster::Stamp kDot = raster::Stamp::square(1);
        painter_->draw(
            [&](Painter& sink)
            {
                raster::stampLine(sink, kDot, raster::pixelOf(a.x), raster::pixelOf(a.y), raster::pixelOf(b.x),
                                  raster::pixelOf(b.y), sink.clip());
            });
    }

    void finish()
    {
        if (!painter_)
            return;
        if (painter_->alive())
            artwork_->commitEdit();
        painter_.reset();
    }

    std::optional<Painter> painter_;
    Artwork* artwork_ = nullptr;
    Point start_, last_;
    bool straight_ = false;
};