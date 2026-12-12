#pragma once
#include <vector>
#include "core/raster/polygon.hpp"
#include "core/raster/shape_raster.hpp"
#include "core/shapes/shape_catalog.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/staged_edit.hpp"

// How a box shape gets onto the picture. Rectangle and Oval have exact rasterizers of
// their own; all the others are a polygon from the catalog. A hard-edged polygon that
// is filled but not outlined also gets a one pixel edge in the fill color, so it
// covers exactly what an outlined one would. Smooth Edges softens the outline; a fill
// is always hard.
namespace shape
{
// The whole pixels a box covers: from the pixel its top-left corner is in to the
// pixel its bottom-right corner is in, inclusive.
inline IRect pixelBox(const Box& b)
{
    return IRect{raster::pixelOf(b.x0), raster::pixelOf(b.y0), raster::pixelOf(b.x1) + 1, raster::pixelOf(b.y1) + 1};
}

// The box whose pixelBox is exactly `px`: from the middle of its first pixel to the
// middle of its last one. A shape that has been settled is kept as whole pixels.
inline Box centerBox(const IRect& px)
{
    return Box{static_cast<float>(px.x0) + 0.5f, static_cast<float>(px.y0) + 0.5f, static_cast<float>(px.x1) - 0.5f,
               static_cast<float>(px.y1) - 0.5f};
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

namespace detail
{
// The corners as a closed line through pixel centers.
inline std::vector<Point> centers(const std::vector<raster::Vertex>& corners)
{
    std::vector<Point> pts;
    pts.reserve(corners.size() + 1);
    for (const raster::Vertex v : corners)
        pts.push_back(Point{static_cast<float>(v.x) + 0.5f, static_cast<float>(v.y) + 0.5f});
    if (!pts.empty())
        pts.push_back(pts.front());
    return pts;
}
} // namespace detail

// Takes the shape off the picture and paints it again in the box `box` (`px` are the
// whole pixels it covers): the fill first, then the outline over it.
inline void paintBoxShape(StagedEdit& edit, const Box& box, const IRect& px)
{
    edit.takeOff();
    const ShapeStyle& style = edit.style();
    const ShapeKind kind = style.options.kind;
    if (style.options.fill)
    {
        edit.fill().draw(
            [&](Painter& sink)
            {
                if (kind == ShapeKind::Rectangle)
                    raster::fillRect(sink, px, sink.clip());
                else if (kind == ShapeKind::Oval)
                    raster::fillEllipse(sink, px, sink.clip());
                else
                {
                    const auto corners = shapes::outline(kind, px);
                    raster::fillPolygon(sink, corners, sink.clip());
                    if (!style.options.outline)
                        raster::strokePolygon(sink, raster::Stamp::round(1), corners, sink.clip());
                }
            });
    }
    if (!style.options.outline)
        return;
    Painter& painter = edit.outline();
    if (style.smooth && kind == ShapeKind::Rectangle)
        smoothOutline(painter, style, rectPoints(box));
    else if (style.smooth && kind == ShapeKind::Oval)
        smoothOutline(painter, style, ellipsePoints(box));
    else if (style.smooth)
        smoothOutline(painter, style, detail::centers(shapes::outline(kind, px)));
    else
        painter.draw(
            [&](Painter& sink)
            {
                if (kind == ShapeKind::Rectangle)
                    raster::outlineRect(sink, style.stamp, px, sink.clip());
                else if (kind == ShapeKind::Oval)
                    raster::outlineEllipse(sink, style.stamp, px, sink.clip());
                else
                    raster::strokePolygon(sink, style.stamp, shapes::outline(kind, px), sink.clip());
            });
}
} // namespace shape
