#pragma once
#include <algorithm>
#include <cmath>
#include "liteui.hpp"

// The checkerboard that shows through the transparent pixels of the picture (Phase 9). Drawn under
// the picture's textures, so an opaque pixel hides it; it is not part of the picture and never saved.
//
// liteui has no pattern fill, so the dark squares are DASHED LINES a cell wide: one path of all the
// even rows and one of all the odd rows, the dash pattern of the second one shifted by a cell. Two
// strokes draw any number of squares, and only the rows that reach `area` are drawn.

inline constexpr float kCheckerCell = 8.0f;        // one square, in canvas units (not zoomed)
inline constexpr float kNavigatorCheckerCell = 4.0f; // the thumbnail's

// Fills the rectangle (x, y, w, h) with the checkerboard, anchored at its top left corner so it
// moves with the picture, but only the part of it inside `area`. The caller has clipped to the page.
inline void drawCheckerboard(CanvasContext& ctx, float x, float y, float w, float h, float cell, const DirtyRect& area)
{
    const float x0 = std::max(x, area.x), x1 = std::min(x + w, area.right());
    const float y0 = std::max(y, area.y), y1 = std::min(y + h, area.bottom());
    if (!(x1 > x0) || !(y1 > y0) || !(cell > 0.0f))
        return;
    ctx.setFillColor(Color{255, 255, 255}); // the light squares
    ctx.fillRect(x0, y0, x1 - x0, y1 - y0);

    const int first = static_cast<int>(std::floor((y0 - y) / cell));
    const int last = static_cast<int>(std::ceil((y1 - y) / cell)) - 1;
    const float period = 2.0f * cell;
    const float phase = std::fmod(x0 - x, period); // where in the pattern the left edge of the area is
    ctx.setStrokeColor(Color{204, 204, 204}); // the dark squares
    ctx.setLineWidth(cell);
    ctx.setLineDash({cell, cell});
    for (int parity = 0; parity < 2; ++parity)
    {
        // Even rows have their dark squares on the odd columns: the pattern is shifted by one cell.
        ctx.setLineDashOffset(parity == 0 ? std::fmod(phase + cell, period) : phase);
        ctx.beginPath();
        for (int r = first; r <= last; ++r)
        {
            if ((((r % 2) + 2) % 2) != parity)
                continue;
            const float cy = y + (static_cast<float>(r) + 0.5f) * cell;
            ctx.moveTo(x0, cy);
            ctx.lineTo(x1, cy);
        }
        ctx.stroke();
    }
    ctx.setLineDash({}); // solid again for whoever draws next
    ctx.setLineDashOffset(0.0f);
}
