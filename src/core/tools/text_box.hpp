#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "core/geometry/irect.hpp"
#include "core/geometry/point.hpp"
#include "core/tools/box_handles.hpp"

// Where the pointer is relative to an open text box, and the box a drag makes.
namespace text_box
{
inline constexpr int kMinWidth = 16;

enum class Zone
{
    Handle,  // one of the 8 resize handles
    Inside,  // on the text: place the caret, select
    Border,  // just outside the edge: move the box
    Outside, // keeps the text and starts over
};

// `reach` is a handle's hit radius in picture pixels.
inline Zone zoneAt(const IRect& box, Point p, float reach, shape::BoxGrab* grab = nullptr)
{
    const shape::BoxGrab g = shape::grabBox(box, p, reach);
    if (grab)
        *grab = g;
    if (g.part == shape::BoxGrab::Part::Handle)
        return Zone::Handle;
    if (g.part == shape::BoxGrab::Part::Inside)
        return Zone::Inside;
    const float ring = 2 * reach;
    const bool near = p.x >= static_cast<float>(box.x0) - ring && p.x <= static_cast<float>(box.x1) + ring &&
                      p.y >= static_cast<float>(box.y0) - ring && p.y <= static_cast<float>(box.y1) + ring;
    return near ? Zone::Border : Zone::Outside;
}

inline IRect fromDrag(Point a, Point b)
{
    auto px = [](float v) { return static_cast<int>(std::lround(std::clamp(v, -1.0e6f, 1.0e6f))); };
    const int x = px(std::min(a.x, b.x)), y = px(std::min(a.y, b.y));
    return IRect{x, y, x + std::max(std::abs(px(b.x - a.x)), kMinWidth), y + std::max(std::abs(px(b.y - a.y)), 1)};
}
} // namespace text_box
