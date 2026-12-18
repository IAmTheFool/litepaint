#pragma once
#include <cmath>
#include "core/raster/lines.hpp"
#include "core/raster/stamp.hpp"
#include "core/tools/freehand_tool.hpp"

// Paint's Eraser. It paints COLOR 2 (usually white), opaque, with the brush's width
// and a round tip, so on an ordinary picture erasing is painting. When the
// document's background is transparent (ColorState::transparentBack) it takes the
// picture away instead and leaves transparent pixels: the same strokes, the Painter's erase
// mode. The opacity setting does not apply.
//
//   left button   paints Color 2 over everything it touches (or erases it to transparent)
//   right button  the COLOR ERASER: replaces only the pixels that are exactly
//                 Color 1 with Color 2 (or erases only those), and leaves every other pixel alone
//
// Edges are hard pixels (a stamp pressed along a Bresenham line) unless the smoothing
// flag is on, which draws anti-aliased capsules instead. The color
// eraser is always hard-edged: "exactly Color 1" has no half-covered pixels.
class EraserTool final : public FreehandTool
{
public:
    bool usesColor() const override { return false; }

    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        // The context's colors are the pressed button's: left gives (Color 1, Color 2),
        // right gives (Color 2, Color 1). The eraser always paints Color 2.
        colorEraser_ = info.button == PointerButton::Right;
        paint_ = colorEraser_ ? ctx.color : ctx.altColor;
        paint_.a = 255;
        match_ = colorEraser_ ? ctx.altColor : Rgba8{};
        match_.a = 255;
        toTransparent_ = ctx.transparentBack;
        bitmap_ = &ctx.art.bitmap();
        FreehandTool::pointerDown(ctx, docPos, info);
    }

protected:
    Rgba8 paintColor(const ToolContext&) const override { return paint_; }
    PaintMode paintMode(const ToolContext&) const override { return toTransparent_ ? PaintMode::Erase : PaintMode::Over; }
    bool smoothEdges(const ToolContext& ctx) const override { return !colorEraser_ && ctx.smoothEdges; }

    void begin(Painter& painter, Point p) override
    {
        stamp_ = raster::Stamp::round(static_cast<int>(std::lround(width())));
        extend(painter, p, p);
    }

    void extend(Painter& painter, Point from, Point to) override
    {
        painter.draw(
            [&](Painter& sink)
            {
                if (colorEraser_)
                {
                    if (!toTransparent_ && match_ == paint_)
                        return; // replacing a color with itself changes nothing
                    OnlyColor only{sink, *bitmap_, match_};
                    raster::stampLine(only, stamp_, raster::pixelOf(from.x), raster::pixelOf(from.y),
                                      raster::pixelOf(to.x), raster::pixelOf(to.y), sink.clip());
                }
                else if (smooth())
                    raster::capsule(sink, raster::toFixed(from.x, from.y), raster::toFixed(to.x, to.y),
                                    raster::capsuleRadius(width()), sink.clip());
                else
                    raster::stampLine(sink, stamp_, raster::pixelOf(from.x), raster::pixelOf(from.y),
                                      raster::pixelOf(to.x), raster::pixelOf(to.y), sink.clip());
            });
    }

private:
    // Passes a pixel on to the painter only where the picture still has `match`.
    struct OnlyColor
    {
        Painter& to;
        const Bitmap& bm;
        Rgba8 match;
        void plot(int x, int y, std::uint8_t coverage)
        {
            if (bm.contains(x, y) && bm.at(x, y) == match)
                to.plot(x, y, coverage);
        }
    };

    raster::Stamp stamp_;
    Rgba8 paint_ = kPageColor;
    Rgba8 match_{};
    const Bitmap* bitmap_ = nullptr;
    bool colorEraser_ = false;
    bool toTransparent_ = false; // erase to transparent, not to Color 2 (read at the press)
};
