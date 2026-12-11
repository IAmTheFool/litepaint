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

namespace smoothing_detail
{
// One interior vertex `cur` between `prev` and `next`: a corner is kept as a line to
// it, anything gentler becomes a curve through the midpoint of `cur` and `next`.
template <class PathSink>
void vertex(Point prev, Point cur, Point next, PathSink& sink)
{
    // cos of the largest turn that still counts as smooth
    const float cosLimit = std::cos(kCornerTurnDegrees * 3.14159265358979f / 180.0f);
    const float ax = cur.x - prev.x, ay = cur.y - prev.y;
    const float bx = next.x - cur.x, by = next.y - cur.y;
    const float la = std::sqrt(ax * ax + ay * ay), lb = std::sqrt(bx * bx + by * by);
    // A repeated point has no direction: not a corner.
    const bool corner = la != 0.0f && lb != 0.0f && (ax * bx + ay * by) / (la * lb) < cosLimit;
    if (corner)
        sink.lineTo(cur);
    else
        sink.quadTo(cur, Point{(cur.x + next.x) / 2, (cur.y + next.y) / 2});
}
} // namespace smoothing_detail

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
    for (size_t i = 1; i + 1 < n; ++i)
        smoothing_detail::vertex(pts[i - 1], pts[i], pts[i + 1], sink);
    sink.lineTo(pts[n - 1]);
}

// The same path, built one point at a time while a stroke is drawn: the steps for
// the points added so far, ending at the midpoint after the last vertex. add() each
// point, then finish() to run the path on to the last point; the steps are exactly
// those smoothPath gives for the whole list, in the same order. The path can only
// be drawn up to a vertex once the point after it is known, so the end of a stroke
// being drawn is about half a segment behind the pointer until finish().
class PathSmoother
{
public:
    void reset() { n_ = 0; }
    size_t count() const { return n_; }

    template <class PathSink>
    void add(Point p, PathSink& sink)
    {
        if (n_ == 0)
        {
            a_ = p;
        }
        else if (n_ == 1)
        {
            b_ = p;
            sink.moveTo(a_);
        }
        else
        {
            smoothing_detail::vertex(a_, b_, p, sink);
            a_ = b_;
            b_ = p;
        }
        ++n_;
    }

    template <class PathSink>
    void finish(PathSink& sink)
    {
        if (n_ >= 2)
            sink.lineTo(b_);
        n_ = 0;
    }

private:
    Point a_, b_; // the last two points
    size_t n_ = 0;
};
