#pragma once
#include "core/raster/shape_raster.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"

namespace shape
{
// The whole pixels a box covers: from the pixel its top-left corner is in to the
// pixel its bottom-right corner is in, inclusive.
inline IRect pixelBox(const Box& b)
{
    return IRect{raster::pixelOf(b.x0), raster::pixelOf(b.y0), raster::pixelOf(b.x1) + 1, raster::pixelOf(b.y1) + 1};
}

// Paints a closed polyline of smooth lines through `pts` (the outline of a smooth shape).
inline void smoothOutline(Painter& painter, const ShapeStyle& style, const std::vector<Point>& pts)
{
    painter.draw(
        [&](Painter& sink)
        {
            for (std::size_t i = 0; i + 1 < pts.size(); ++i)
                raster::capsule(sink, raster::toFixed(pts[i].x, pts[i].y), raster::toFixed(pts[i + 1].x, pts[i + 1].y),
                                raster::capsuleRadius(style.width), sink.clip());
        });
}
} // namespace shape

// A rectangle outline. Shift makes a square, Alt draws from the center. Kept only
// if both sides are at least `minDist`.
class RectTool final : public ShapeTool
{
protected:
    bool paintShape(Painter& painter, const ShapeStyle& style, Point start, Point end, const PointerMods& mods,
                    float minDist) const override
    {
        const shape::Box box = shape::makeBox(start, end, mods.shift, mods.alt);
        if (box.w() < minDist || box.h() < minDist)
            return false;
        if (style.smooth)
            shape::smoothOutline(painter, style, shape::rectPoints(box));
        else
            painter.draw([&](Painter& sink) { raster::outlineRect(sink, style.stamp, shape::pixelBox(box), sink.clip()); });
        return true;
    }
};
