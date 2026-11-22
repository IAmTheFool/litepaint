#pragma once
#include <cmath>
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"

// A straight line: 2 points. Shift snaps to 45 degrees, Alt makes the press
// point the middle of the line. Kept only if it is at least `minDist` long.
class LineTool final : public ShapeTool
{
protected:
    std::vector<Point> shapePoints(Point start, Point end, const PointerMods& mods,
                                   float minDist) const override
    {
        if (mods.shift)
            end = shape::constrainLine(start, end);
        Point from = start;
        if (mods.alt)
            from = Point{2 * start.x - end.x, 2 * start.y - end.y};
        const float dx = end.x - from.x, dy = end.y - from.y;
        if (std::sqrt(dx * dx + dy * dy) < minDist)
            return {};
        return {from, end};
    }
};
