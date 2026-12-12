#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "core/geometry/irect.hpp"
#include "core/geometry/point.hpp"

// The eight resize handles of a settled box shape, and what dragging one (or the
// inside) does to the box. Pure geometry on whole pixels, no state.
namespace shape
{
// A press this close to a handle (screen units) takes the handle.
inline constexpr float kHandleHit = 6.0f;

// Which sides of the box a handle moves.
struct HandleSpot
{
    bool left = false, right = false, top = false, bottom = false;
};

inline constexpr std::array<HandleSpot, 8> kHandleSpots{{
    {true, false, true, false},  // top left
    {false, false, true, false}, // top
    {false, true, true, false},  // top right
    {true, false, false, false}, // left
    {false, true, false, false}, // right
    {true, false, false, true},  // bottom left
    {false, false, false, true}, // bottom
    {false, true, false, true},  // bottom right
}};

// Where a handle sits: on the outer edge of the box, or the middle of that side.
inline Point handlePoint(const IRect& px, const HandleSpot& h)
{
    const float x0 = static_cast<float>(px.x0), x1 = static_cast<float>(px.x1);
    const float y0 = static_cast<float>(px.y0), y1 = static_cast<float>(px.y1);
    return Point{h.left ? x0 : h.right ? x1 : (x0 + x1) / 2, h.top ? y0 : h.bottom ? y1 : (y0 + y1) / 2};
}

// What a press hit.
struct BoxGrab
{
    enum class Part
    {
        None,
        Handle,
        Inside, // moves the whole box
    };
    Part part = Part::None;
    HandleSpot spot{};
    Point offset{}; // from the press to the handle, so the handle does not jump to the pointer
};

// The handle nearest to `p` within `reach` (document units), else the inside of the
// box, else nothing. A corner wins a tie with the side next to it.
inline BoxGrab grabBox(const IRect& px, Point p, float reach)
{
    BoxGrab best;
    float bestDist = reach * reach;
    for (const HandleSpot& h : kHandleSpots)
    {
        const Point hp = handlePoint(px, h);
        const float dx = p.x - hp.x, dy = p.y - hp.y;
        const float d = dx * dx + dy * dy;
        if (d < bestDist || (d == bestDist && best.part == BoxGrab::Part::None))
        {
            bestDist = d;
            best = BoxGrab{BoxGrab::Part::Handle, h, Point{hp.x - p.x, hp.y - p.y}};
        }
    }
    if (best.part == BoxGrab::Part::None && p.x >= static_cast<float>(px.x0) && p.x < static_cast<float>(px.x1) &&
        p.y >= static_cast<float>(px.y0) && p.y < static_cast<float>(px.y1))
        best.part = BoxGrab::Part::Inside;
    return best;
}

// The box after the pointer went from `press` to `pos` holding `grab`, from `orig`
// (the box when it was taken). A handle puts its sides on the grid lines nearest the
// pointer; the opposite sides stay, and dragging past them flips the box. The box is
// never smaller than one pixel. Positions far off the page are clamped, so nothing
// overflows.
inline IRect dragBox(const IRect& orig, const BoxGrab& grab, Point press, Point pos)
{
    static constexpr float kLimit = 1.0e6f;
    auto line = [](float v) { return static_cast<int>(std::lround(std::clamp(std::isnan(v) ? 0.0f : v, -kLimit, kLimit))); };
    if (grab.part == BoxGrab::Part::Inside)
    {
        const int dx = line(pos.x - press.x), dy = line(pos.y - press.y);
        return IRect{orig.x0 + dx, orig.y0 + dy, orig.x1 + dx, orig.y1 + dy};
    }
    const float qx = pos.x + grab.offset.x, qy = pos.y + grab.offset.y;
    int x0 = orig.x0, x1 = orig.x1, y0 = orig.y0, y1 = orig.y1;
    if (grab.spot.left)
        x0 = line(qx);
    if (grab.spot.right)
        x1 = line(qx);
    if (grab.spot.top)
        y0 = line(qy);
    if (grab.spot.bottom)
        y1 = line(qy);
    if (x0 > x1)
        std::swap(x0, x1);
    if (y0 > y1)
        std::swap(y0, y1);
    return IRect{x0, y0, std::max(x1, x0 + 1), std::max(y1, y0 + 1)};
}
} // namespace shape
