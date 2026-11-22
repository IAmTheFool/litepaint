#pragma once
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"

// A rectangle outline: 5 points (closed). Shift makes a square, Alt draws from
// the center. Kept only if both sides are at least `minDist`.
class RectTool final : public ShapeTool
{
protected:
    std::vector<Point> shapePoints(Point start, Point end, const PointerMods& mods,
                                   float minDist) const override
    {
        const shape::Box box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.w() < minDist || box.h() < minDist)
            return {};
        return shape::rectPoints(box);
    }
};
