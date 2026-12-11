#pragma once
#include <cmath>
#include "core/raster/lines.hpp"
#include "core/raster/stamp.hpp"
#include "core/tools/freehand_tool.hpp"

// Erases by painting the page color, opaque (Decision D5: the picture has no
// transparency, so erasing is painting white), with the brush's width and a round
// tip. The opacity setting does not apply. Edges are hard pixels (a stamp pressed
// along a Bresenham line) unless the smoothing flag is on, which draws anti-aliased
// capsules instead (Decision D3).
class EraserTool final : public FreehandTool
{
public:
    bool usesColor() const override { return false; }

protected:
    Rgba8 paintColor(const ToolContext&) const override { return kPageColor; }
    bool smoothEdges(const ToolContext& ctx) const override { return ctx.smoothEdges; }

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
                if (smooth())
                    raster::capsule(sink, raster::toFixed(from.x, from.y), raster::toFixed(to.x, to.y),
                                    raster::capsuleRadius(width()), sink.clip());
                else
                    raster::stampLine(sink, stamp_, raster::pixelOf(from.x), raster::pixelOf(from.y),
                                      raster::pixelOf(to.x), raster::pixelOf(to.y), sink.clip());
            });
    }

private:
    raster::Stamp stamp_;
};
