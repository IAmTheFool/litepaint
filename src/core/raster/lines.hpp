#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include "core/geometry/irect.hpp"
#include "core/geometry/point.hpp"
#include "core/raster/stamp.hpp"

namespace raster
{

// ---- Aliased lines: Bresenham, with a stamp at every step ----

// Calls fn(x, y) for each pixel of the straight line from (x0, y0) to (x1, y1),
// both ends included. Integers only. The line between two points is the same
// whichever way round they are given (the ends are put in a fixed order first,
// because the classic algorithm breaks ties differently in each direction), so
// the PIXELS are always the same; the ORDER they are visited in is not promised.
template <class Fn>
void bresenham(int x0, int y0, int x1, int y1, Fn&& fn)
{
    if (y1 < y0 || (y1 == y0 && x1 < x0))
    {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -(y1 - y0); // never positive: the line always goes down (or along)
    int err = dx + dy;
    for (;;)
    {
        fn(x0, y0);
        if (x0 == x1 && y0 == y1)
            return;
        const int e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += 1;
        }
    }
}

// A thick aliased line: the stamp pressed at every Bresenham pixel. With a size 1
// stamp it is exactly the Bresenham line. Steps whose stamp cannot reach `clip`
// are skipped, so a line mostly outside the picture costs only its visible part.
template <class Sink>
void stampLine(Sink& sink, const Stamp& st, int x0, int y0, int x1, int y1, const IRect& clip)
{
    Stamper<Sink> stamper(sink, st, clip);
    bresenham(x0, y0, x1, y1, [&](int x, int y) { stamper.press(x, y); });
}

// ---- Smooth lines: a capsule, in fixed point ----

// Positions for the smooth line are whole numbers of 1/16 pixel. Pixel (i, j) has
// its center at (16 i + 8, 16 j + 8). Whole numbers keep the result identical on
// every compiler.
inline constexpr int kSub = 16;

struct Fixed
{
    int x = 0, y = 0;
};

// A position in document units (pixel i spans i to i + 1) as fixed point, rounded
// to the nearest 1/16 pixel. The positions are clamped to +-2^20 pixels, far past
// anything on screen, so the arithmetic below cannot overflow.
inline constexpr float kFixedLimit = 1048576.0f;

inline Fixed toFixed(float x, float y)
{
    // NaN (which no comparison orders) is taken as 0.
    auto one = [](float v) { return std::isnan(v) ? 0 : static_cast<int>(std::lround(std::clamp(v, -kFixedLimit, kFixedLimit) * kSub)); };
    return Fixed{one(x), one(y)};
}

inline int floorDiv(int a, int b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0)) ? 1 : 0); }

// Reports every pixel the segment a-b swept by a disc of radius `radius` (1/16 pixel)
// touches, inside `clip`, with a coverage that falls from 255 to 0 across one pixel
// at the edge (an anti-aliased line with round ends; a = b gives a disc). A pixel
// is fully covered when its center is at least half a pixel inside the edge. The
// coverage of a pixel does not depend on the order or on which line it is part of:
// joining capsules end to end gives round joins with no seam.
template <class Sink>
void capsule(Sink& sink, Fixed a, Fixed b, int radius, const IRect& clip)
{
    radius = std::max(radius, 0);
    const IRect box{floorDiv(std::min(a.x, b.x) - radius - 2 * kSub, kSub),
                    floorDiv(std::min(a.y, b.y) - radius - 2 * kSub, kSub),
                    floorDiv(std::max(a.x, b.x) + radius + 2 * kSub, kSub) + 1,
                    floorDiv(std::max(a.y, b.y) + radius + 2 * kSub, kSub) + 1};
    const IRect area = box.intersect(clip);
    if (area.empty())
        return;

    const long long abx = static_cast<long long>(b.x) - a.x, aby = static_cast<long long>(b.y) - a.y;
    const long long len2 = abx * abx + aby * aby;
    const double invLen = len2 > 0 ? 1.0 / std::sqrt(static_cast<double>(len2)) : 0.0;

    for (int py = area.y0; py < area.y1; ++py)
        for (int px = area.x0; px < area.x1; ++px)
        {
            const long long cx = static_cast<long long>(px) * kSub + kSub / 2;
            const long long cy = static_cast<long long>(py) * kSub + kSub / 2;
            const long long apx = cx - a.x, apy = cy - a.y;
            const long long dot = apx * abx + apy * aby;
            double dist;
            if (len2 == 0 || dot <= 0)
                dist = std::sqrt(static_cast<double>(apx * apx + apy * apy));
            else if (dot >= len2)
            {
                const long long bpx = cx - b.x, bpy = cy - b.y;
                dist = std::sqrt(static_cast<double>(bpx * bpx + bpy * bpy));
            }
            else
                dist = std::fabs(static_cast<double>(apx * aby - apy * abx)) * invLen;

            // How far inside the edge the center is, in 1/16 pixel, plus half a pixel.
            const int v = radius + kSub / 2 - static_cast<int>(dist + 0.5);
            if (v <= 0)
                continue;
            sink.plot(px, py, static_cast<std::uint8_t>(v >= kSub ? 255 : (v * 255 + kSub / 2) / kSub));
        }
}

// The pixel a document position is in: pixel i spans i to i + 1, so this is the floor.
// Clamped to +-2^20, so a pointer far outside the picture cannot overflow anything.
inline int pixelOf(float v)
{
    return std::isnan(v) ? 0 : static_cast<int>(std::floor(std::clamp(v, -kFixedLimit, kFixedLimit)));
}

// The points of the quadratic curve from p0 to p2 with control point c, after p0: calls
// fn(Fixed) for each, the last being exactly p2. It is cut in as many pieces as its
// length asks for (about one per 4 pixels, between 2 and 32). Each point is the exact
// rational value of the curve rounded to 1/16 pixel, in integers only.
template <class Fn>
void flattenQuad(Fixed p0, Fixed c, Fixed p2, Fn&& fn)
{
    auto len = [](Fixed a, Fixed b) { return std::hypot(static_cast<double>(a.x) - b.x, static_cast<double>(a.y) - b.y); };
    const double pixels = (len(p0, c) + len(c, p2)) / kSub;
    const int n = static_cast<int>(std::clamp(std::ceil(pixels / 4.0), 2.0, 32.0));
    const long long nn = static_cast<long long>(n) * n;
    for (int k = 1; k <= n; ++k)
    {
        if (k == n)
        {
            fn(p2);
            break;
        }
        const long long a = static_cast<long long>(n - k) * (n - k), b = 2LL * k * (n - k), d = static_cast<long long>(k) * k;
        auto at = [&](int v0, int vc, int v2)
        {
            const long long num = a * v0 + b * vc + d * v2 + nn / 2; // round half up
            return static_cast<int>(num >= 0 ? num / nn : -((-num + nn - 1) / nn));
        };
        fn(Fixed{at(p0.x, c.x, p2.x), at(p0.y, c.y, p2.y)});
    }
}

// The radius, in 1/16 pixel, of a line `width` pixels wide (0 to 4096; NaN counts as 0).
inline int capsuleRadius(float width)
{
    return std::isnan(width) ? 0 : static_cast<int>(std::lround(std::clamp(width, 0.0f, 4096.0f) * (kSub / 2.0f)));
}

// What the steps of a smoothed path (core/geometry/smoothing.hpp: moveTo, lineTo,
// quadTo) are drawn as: each straight piece, and each short piece a curve is cut
// into, is a capsule reported to `sink`. The pen and the importer of old .litepaint
// strokes both draw this way, so they look the same. `cur()` is where the path is,
// so a path can go on across calls.
template <class Sink>
class CapsulePath
{
public:
    CapsulePath(Sink& sink, float width, const IRect& clip, Fixed cur = {})
        : sink_(sink), radius_(capsuleRadius(width)), clip_(clip), cur_(cur) {}

    Fixed cur() const { return cur_; }
    void moveTo(Point p) { cur_ = toFixed(p.x, p.y); }
    void lineTo(Point p) { piece(toFixed(p.x, p.y)); }
    void quadTo(Point control, Point p)
    {
        flattenQuad(cur_, toFixed(control.x, control.y), toFixed(p.x, p.y), [&](Fixed to) { piece(to); });
    }
    // A dot of the line's width at `p` (a path of one point).
    void dot(Point p)
    {
        const Fixed f = toFixed(p.x, p.y);
        capsule(sink_, f, f, radius_, clip_);
        cur_ = f;
    }

private:
    void piece(Fixed to)
    {
        capsule(sink_, cur_, to, radius_, clip_);
        cur_ = to;
    }

    Sink& sink_;
    int radius_;
    IRect clip_;
    Fixed cur_;
};


} // namespace raster
