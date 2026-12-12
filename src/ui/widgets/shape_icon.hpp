#pragma once
#include "liteui.hpp"
#include "core/shapes/shape_catalog.hpp"

// The glyph of a catalog shape, drawn from the same outline the tool paints, so a
// new shape needs no icon of its own.
inline void drawShapeIcon(CanvasContext& ctx, ShapeKind kind, float w, float h)
{
    constexpr int kGrid = 1000;
    const auto corners = shapes::outline(kind, IRect{0, 0, kGrid + 1, kGrid + 1});
    if (corners.empty())
        return;
    auto x = [w](int v) { return w * (0.14f + 0.72f * static_cast<float>(v) / kGrid); };
    auto y = [h](int v) { return h * (0.18f + 0.64f * static_cast<float>(v) / kGrid); };
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.6f);
    ctx.setLineJoin(LineJoin::Round);
    ctx.beginPath();
    ctx.moveTo(x(corners.front().x), y(corners.front().y));
    for (const raster::Vertex v : corners)
        ctx.lineTo(x(v.x), y(v.y));
    ctx.closePath();
    ctx.stroke();
}
