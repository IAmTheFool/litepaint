#pragma once
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"

// An ellipse outline inscribed in the dragged box: shape::kEllipseSegments + 1
// points (closed). Shift makes a circle, Alt draws from the center. Kept only
// if both sides are at least `minDist`.
class EllipseTool final : public ShapeTool
{
protected:
    std::vector<Point> shapePoints(Point start, Point end, const PointerMods& mods,
                                   float minDist) const override
    {
        const shape::Box box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.w() < minDist || box.h() < minDist)
            return {};
        return shape::ellipsePoints(box);
    }
};
