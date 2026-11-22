#pragma once
#include <cmath>
#include <vector>
#include "core/geometry/point.hpp"

// How a stroke's sampled points are turned into a path for drawing. The stored
// points never change (the file and undo are untouched); only the way they are
// replayed does.
//
// A freehand stroke through raw samples shows corners where the pointer was
// sampled coarsely. Instead the path runs through the MIDPOINTS of consecutive
// points as quadratic curves, with each sampled point as the control point
// (the classic "midpoint smoothing"): it is smooth where the samples bend a
// little, never overshoots them, and starts and ends exactly on the first and
// last point.
//
// A vertex that turns sharply stays a corner, so the corners of a rectangle
// (and a deliberate V in a freehand stroke) are not rounded off.
inline constexpr float kCornerTurnDegrees = 60.0f; // a turn of more than this is kept as a corner

// Calls `sink` for each step of the path: sink.moveTo(Point) once, then
// sink.lineTo(Point) and sink.quadTo(Point control, Point to). Nothing is
// emitted for fewer than 2 points (a dot is not a path). Doesn't allocate.
template <class PathSink>
void smoothPath(const std::vector<Point>& pts, PathSink& sink)
{
    const size_t n = pts.size();
    if (n < 2)
        return;
    sink.moveTo(pts[0]);

    // cos of the largest turn that still counts as smooth
    const float cosLimit = std::cos(kCornerTurnDegrees * 3.14159265358979f / 180.0f);
    auto isCorner = [&](size_t i) // an interior vertex, 1 <= i <= n-2
    {
        const float ax = pts[i].x - pts[i - 1].x, ay = pts[i].y - pts[i - 1].y;
        const float bx = pts[i + 1].x - pts[i].x, by = pts[i + 1].y - pts[i].y;
        const float la = std::sqrt(ax * ax + ay * ay), lb = std::sqrt(bx * bx + by * by);
        if (la == 0.0f || lb == 0.0f)
            return false; // a repeated point has no direction: not a corner
        return (ax * bx + ay * by) / (la * lb) < cosLimit;
    };

    for (size_t i = 1; i + 1 < n; ++i)
    {
        if (isCorner(i))
        {
            sink.lineTo(pts[i]);
        }
        else
        {
            const Point mid{(pts[i].x + pts[i + 1].x) / 2, (pts[i].y + pts[i + 1].y) / 2};
            sink.quadTo(pts[i], mid);
        }
    }
    sink.lineTo(pts[n - 1]);
}
