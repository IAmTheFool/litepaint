#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include "core/geometry/irect.hpp"
#include "core/geometry/point.hpp"

// The eight stretch handles of a selection frame.
struct Handle
{
    int hx = 0, hy = 0; // -1 left/top, 0 middle, +1 right/bottom
};

inline constexpr Handle kHandles[] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
inline constexpr int kMaxStretchSide = 8192;

inline Point handlePoint(const IRect& r, Handle h)
{
    const auto at = [](int lo, int hi, int side) {
        return static_cast<float>(lo) + static_cast<float>(hi - lo) * static_cast<float>(side + 1) * 0.5f;
    };
    return Point{at(r.x0, r.x1, h.hx), at(r.y0, r.y1, h.hy)};
}

// The handle under `p`, reaching `reach` document units. Inside the frame the
// reach shrinks, so that a small selection can still be grabbed and moved.
inline std::optional<Handle> handleAt(const IRect& r, Point p, float reach)
{
    const bool inside = p.x > static_cast<float>(r.x0) && p.x < static_cast<float>(r.x1) &&
                        p.y > static_cast<float>(r.y0) && p.y < static_cast<float>(r.y1);
    if (inside)
        reach = std::min(reach, static_cast<float>(std::min(r.width(), r.height())) * 0.25f);
    std::optional<Handle> best;
    float bestDistance = 0;
    for (const Handle h : kHandles) // the nearest: reaches overlap when small
    {
        const Point c = handlePoint(r, h);
        const float dx = std::abs(p.x - c.x), dy = std::abs(p.y - c.y);
        if (dx <= reach && dy <= reach && (!best || dx + dy < bestDistance))
        {
            best = h;
            bestDistance = dx + dy;
        }
    }
    return best;
}

// `start` with the edges of `h` dragged to `p`. Never mirrors: at least one
// pixel stays. `keepShape` (Shift, on a corner) keeps the proportions.
inline IRect stretched(const IRect& start, Handle h, Point p, bool keepShape)
{
    const int x = static_cast<int>(std::lround(p.x)), y = static_cast<int>(std::lround(p.y));
    int w = start.width(), ht = start.height();
    if (h.hx != 0)
        w = std::clamp(h.hx > 0 ? x - start.x0 : start.x1 - x, 1, kMaxStretchSide);
    if (h.hy != 0)
        ht = std::clamp(h.hy > 0 ? y - start.y0 : start.y1 - y, 1, kMaxStretchSide);
    if (keepShape && h.hx != 0 && h.hy != 0)
    {
        const float s = std::max(static_cast<float>(w) / static_cast<float>(start.width()),
                                 static_cast<float>(ht) / static_cast<float>(start.height()));
        w = std::clamp(static_cast<int>(std::lround(static_cast<float>(start.width()) * s)), 1, kMaxStretchSide);
        ht = std::clamp(static_cast<int>(std::lround(static_cast<float>(start.height()) * s)), 1, kMaxStretchSide);
    }
    const int x0 = h.hx < 0 ? start.x1 - w : start.x0;
    const int y0 = h.hy < 0 ? start.y1 - ht : start.y0;
    return IRect{x0, y0, x0 + w, y0 + ht};
}
