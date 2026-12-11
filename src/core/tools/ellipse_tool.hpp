#pragma once
#include "core/raster/shape_raster.hpp"
#include "core/tools/rect_tool.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"

// An ellipse outline inscribed in the dragged box. Shift makes a circle, Alt draws
// from the center. Kept only if both sides are at least `minDist`.
class EllipseTool final : public ShapeTool
{
protected:
    bool paintShape(Painter& painter, const ShapeStyle& style, Point start, Point end, const PointerMods& mods,
                    float minDist) const override
    {
        const shape::Box box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.w() < minDist || box.h() < minDist)
            return false;
        if (style.smooth)
            shape::smoothOutline(painter, style, shape::ellipsePoints(box));
        else
            painter.draw([&](Painter& sink) { raster::outlineEllipse(sink, style.stamp, shape::pixelBox(box), sink.clip()); });
        return true;
    }
};
