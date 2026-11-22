#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "core/geometry/point.hpp"

// Pure geometry for the shape tools, in document units. No state.
namespace shape
{

inline constexpr int kEllipseSegments = 64; // an ellipse is a closed polyline of this many segments

// An axis-aligned box, x0 <= x1 and y0 <= y1.
struct Box
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float w() const { return x1 - x0; }
    float h() const { return y1 - y0; }
};

// Snaps the direction a -> b to the nearest multiple of 45 degrees, keeping the
// length. a == b gives b. The eight directions are exact (no cos/sin), so a
// horizontal or vertical result has exactly 0 in the other coordinate.
inline Point constrainLine(Point a, Point b)
{
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len == 0.0f)
        return b;
    constexpr float kPi = 3.14159265358979f;
    const int k = (static_cast<int>(std::lround(std::atan2(dy, dx) / (kPi / 4))) + 8) % 8;
    constexpr float s = 0.70710678f;
    static constexpr float ux[8] = {1, s, 0, -s, -1, -s, 0, s};
    static constexpr float uy[8] = {0, s, 1, s, 0, -s, -1, -s};
    return Point{a.x + len * ux[k], a.y + len * uy[k]};
}

// The box for a drag from `a` to `b`.
//   square:     the sides become equal (the longer drag side), toward `b`.
//   fromCenter: `a` is the center and `b` a corner, so the box grows both ways.
inline Box makeBox(Point a, Point b, bool square, bool fromCenter)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    if (square)
    {
        const float side = std::max(std::fabs(dx), std::fabs(dy));
        dx = dx < 0 ? -side : side;
        dy = dy < 0 ? -side : side;
    }
    if (fromCenter)
        return Box{a.x - std::fabs(dx), a.y - std::fabs(dy), a.x + std::fabs(dx), a.y + std::fabs(dy)};
    return Box{std::min(a.x, a.x + dx), std::min(a.y, a.y + dy), std::max(a.x, a.x + dx),
               std::max(a.y, a.y + dy)};
}

// Closed outline: 5 points, the last equal to the first.
inline std::vector<Point> rectPoints(const Box& b)
{
    return {Point{b.x0, b.y0}, Point{b.x1, b.y0}, Point{b.x1, b.y1}, Point{b.x0, b.y1},
            Point{b.x0, b.y0}};
}

// Closed outline of the ellipse inscribed in the box: kEllipseSegments + 1
// points, starting at the rightmost point and going clockwise on screen (y
// grows downward); the last point is exactly the first.
inline std::vector<Point> ellipsePoints(const Box& b)
{
    const float cx = (b.x0 + b.x1) / 2, cy = (b.y0 + b.y1) / 2;
    const float rx = b.w() / 2, ry = b.h() / 2;
    constexpr float kTwoPi = 6.28318530717959f;
    std::vector<Point> pts;
    pts.reserve(kEllipseSegments + 1);
    for (int i = 0; i < kEllipseSegments; ++i)
    {
        const float t = kTwoPi * static_cast<float>(i) / kEllipseSegments;
        pts.push_back(Point{cx + rx * std::cos(t), cy + ry * std::sin(t)});
    }
    pts.push_back(pts.front());
    return pts;
}

} // namespace shape
