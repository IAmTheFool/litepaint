#pragma once
#include <cmath>
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"

// A straight line. Shift snaps to 45 degrees, Alt makes the press point the middle
// of the line. Kept only if it is at least `minDist` long.
class LineTool final : public ShapeTool
{
protected:
    bool paintShape(Painter& painter, const ShapeStyle& style, Point start, Point end, const PointerMods& mods,
                    float minDist) const override
    {
        if (mods.shift)
            end = shape::constrainLine(start, end);
        Point from = start;
        if (mods.alt)
            from = Point{2 * start.x - end.x, 2 * start.y - end.y};
        const float dx = end.x - from.x, dy = end.y - from.y;
        if (std::sqrt(dx * dx + dy * dy) < minDist)
            return false;
        painter.draw(
            [&](Painter& sink)
            {
                if (style.smooth)
                    raster::capsule(sink, raster::toFixed(from.x, from.y), raster::toFixed(end.x, end.y),
                                    raster::capsuleRadius(style.width), sink.clip());
                else
                    raster::stampLine(sink, style.stamp, raster::pixelOf(from.x), raster::pixelOf(from.y),
                                      raster::pixelOf(end.x), raster::pixelOf(end.y), sink.clip());
            });
        return true;
    }
};
