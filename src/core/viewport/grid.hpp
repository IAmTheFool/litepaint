#pragma once
#include <algorithm>
#include <cmath>

// The pixel grid of the View tab's Gridlines. Pure arithmetic, no liteui.
//
// Like Paint, the grid only shows when the picture is magnified enough for a pixel to
// be a real square: at 400% and up. Below that the lines would be closer than four
// device pixels and would only hide the picture.

inline constexpr float kGridMinZoom = 4.0f; // `Viewport::zoom()`, 1.0 = 100%

inline bool gridVisible(float zoom)
{
    return zoom >= kGridMinZoom * 0.999f; // a zoom that is 400% to within rounding counts
}

// The boundaries between pixels (0 is the page's left or top edge, `docLen` the
// right or bottom one) whose place on screen, `origin + i * k`, falls inside
// [visLo, visHi]. `first > last` when there are none.
struct GridSpan
{
    int first = 0, last = -1;
    bool empty() const { return first > last; }
};

inline GridSpan gridSpan(float origin, float k, float visLo, float visHi, int docLen)
{
    GridSpan s;
    if (!(k > 0.0f) || docLen <= 0 || !std::isfinite(origin) || !std::isfinite(k))
        return s;
    // Kept in float and clamped before the int: a huge zoom must not overflow it.
    const float lo = std::clamp(std::ceil((visLo - origin) / k), 0.0f, static_cast<float>(docLen) + 1.0f);
    const float hi = std::clamp(std::floor((visHi - origin) / k), -1.0f, static_cast<float>(docLen));
    s.first = static_cast<int>(lo);
    s.last = static_cast<int>(hi);
    return s;
}
