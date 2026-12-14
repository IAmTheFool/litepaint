#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
#include "liteui.hpp"
#include "core/tools/overlay.hpp"
#include "ui/panels/page_geometry.hpp"

// Draws what the active tool wants over the picture (resize handles, a dashed box, a
// rubber band; see core/tools/overlay.hpp), and says which part of the canvas that
// takes up. The items are in document units; handles keep their size on screen.
inline constexpr float kHandleDrawSize = 8.0f; // logical units, a square

namespace canvas_overlay_detail
{
inline Point onCanvas(const PageGeometry& pg, Point p) { return Point{pg.ox + p.x * pg.k, pg.oy + p.y * pg.k}; }
} // namespace canvas_overlay_detail

// The canvas region the overlay covers, with room for the handles and their outline.
// Empty for an empty overlay.
inline DirtyRect overlayDamage(const PageGeometry& pg, const ToolOverlay& overlay)
{
    const std::optional<OverlayBounds> b = overlay.bounds();
    if (!b)
        return DirtyRect{};
    const Point a = canvas_overlay_detail::onCanvas(pg, Point{b->x0, b->y0});
    const Point c = canvas_overlay_detail::onCanvas(pg, Point{b->x1, b->y1});
    constexpr float kMargin = kHandleDrawSize / 2 + 3.0f;
    return DirtyRect{a.x - kMargin, a.y - kMargin, (c.x - a.x) + 2 * kMargin, (c.y - a.y) + 2 * kMargin};
}

inline void drawToolOverlay(CanvasContext& ctx, const PageGeometry& pg, const ToolOverlay& overlay)
{
    using canvas_overlay_detail::onCanvas;
    const Color dark{0, 0, 0, 200}, light{255, 255, 255};
    ctx.setLineWidth(1);
    float along = 0; // dashes run on from one segment of a loop to the next
    for (const OverlayItem& it : overlay.items)
    {
        const Point a = onCanvas(pg, it.a), b = onCanvas(pg, it.b);
        switch (it.kind)
        {
        case OverlayKind::DashedRect:
        case OverlayKind::Line:
            for (const bool top : {false, true}) // a dark line first, the light dashes over it
            {
                ctx.setStrokeColor(top ? light : dark);
                ctx.setLineDash(top ? std::vector<float>{4, 4} : std::vector<float>{});
                ctx.setLineDashOffset(std::fmod(along, 8.0f) - static_cast<float>(overlay.phase));
                if (it.kind == OverlayKind::DashedRect)
                    ctx.strokeRect(std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(b.x - a.x), std::fabs(b.y - a.y));
                else
                {
                    ctx.beginPath();
                    ctx.moveTo(a.x, a.y);
                    ctx.lineTo(b.x, b.y);
                    ctx.stroke();
                }
            }
            ctx.setLineDash({});
            ctx.setLineDashOffset(0);
            if (it.kind == OverlayKind::Line)
                along += std::hypot(b.x - a.x, b.y - a.y);
            break;
        case OverlayKind::Highlight:
            ctx.setFillColor(Color{60, 140, 240, 90});
            ctx.fillRect(a.x, a.y, b.x - a.x, b.y - a.y);
            break;
        case OverlayKind::Caret: // dark with a light edge: visible on any picture
            ctx.setFillColor(light);
            ctx.fillRect(a.x - 1.0f, a.y, 3.0f, b.y - a.y);
            ctx.setFillColor(Color{0, 0, 0});
            ctx.fillRect(a.x, a.y, 1.0f, b.y - a.y);
            break;
        case OverlayKind::Handle:
        {
            const float h = kHandleDrawSize / 2;
            ctx.setFillColor(light);
            ctx.fillRect(a.x - h, a.y - h, 2 * h, 2 * h);
            ctx.setStrokeColor(dark);
            ctx.strokeRect(a.x - h + 0.5f, a.y - h + 0.5f, 2 * h - 1, 2 * h - 1);
            break;
        }
        }
    }
}
