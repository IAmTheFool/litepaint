#pragma once
#include <algorithm>
#include <cstdint>
#include "core/geometry/irect.hpp"
#include "core/raster/lines.hpp"
#include "core/raster/stamp.hpp"

// Rectangles and ellipses as pixels. All of it is integer arithmetic, so a shape
// is symmetric exactly and is the same on every compiler. A shape is given as a
// half-open box of whole pixels (IRect): the box [x0, x1) x [y0, y1) of pixels.
// The catalog of the other shapes (stars, arrows, ...) is Phase 4.
namespace raster
{

// The largest distance from the origin a shape's box may have. The ellipse test
// multiplies four sizes together; bounding the box keeps that inside 64 bits, and
// nothing a user can draw on a picture (8192 pixels at most) comes near it.
inline constexpr int kShapeLimit = 16384;

// `r` with every side moved into +-kShapeLimit.
inline IRect limited(const IRect& r)
{
    auto c = [](int v) { return std::clamp(v, -kShapeLimit, kShapeLimit); };
    return IRect{c(r.x0), c(r.y0), c(r.x1), c(r.y1)};
}

// Every pixel of the box, fully covered.
template <class Sink>
void fillRect(Sink& sink, const IRect& r, const IRect& clip)
{
    const IRect a = r.intersect(clip);
    for (int y = a.y0; y < a.y1; ++y)
        for (int x = a.x0; x < a.x1; ++x)
            sink.plot(x, y, 255);
}

// The outline of the box: the four lines through its edge pixels, with the stamp
// pressed along them (so the stamp makes the line thick, and its corners are as
// round or square as the stamp). Does nothing for an empty box.
template <class Sink>
void outlineRect(Sink& sink, const Stamp& st, const IRect& r, const IRect& clip)
{
    const IRect b = limited(r);
    if (b.empty())
        return;
    const int x1 = b.x1 - 1, y1 = b.y1 - 1;
    stampLine(sink, st, b.x0, b.y0, x1, b.y0, clip);
    stampLine(sink, st, x1, b.y0, x1, y1, clip);
    stampLine(sink, st, x1, y1, b.x0, y1, clip);
    stampLine(sink, st, b.x0, y1, b.x0, b.y0, clip);
}

namespace ellipse_detail
{
struct Span
{
    int a = 1, b = 0; // the pixels a..b of a row, inclusive; a > b is none
    bool empty() const { return a > b; }
};

inline long long isqrt(long long n)
{
    if (n <= 0)
        return 0;
    long long r = static_cast<long long>(std::sqrt(static_cast<double>(n)));
    while (r * r > n)
        --r;
    while ((r + 1) * (r + 1) <= n)
        ++r;
    return r;
}

// The pixels of row `row` (0 = the top row of the box) whose center is inside the
// ellipse that fills a w x h box. A pixel is in when
//     (2 i + 1 - w)^2 * h^2 + (2 row + 1 - h)^2 * w^2  <=  w^2 * h^2
// which is the center test multiplied out into integers: it is symmetric, left and right
// and top and bottom, by construction. Columns are 0-based within the box.
inline Span span(long long w, long long h, long long row)
{
    if (row < 0 || row >= h)
        return Span{};
    const long long y = 2 * row + 1 - h;
    const long long x = isqrt(w * w * (h * h - y * y) / (h * h)); // largest |2 i + 1 - w|, as a whole number
    // 2 i + 1 - w must lie in [-x, x] (and has the parity of w - 1).
    long long lo = (w - 1 - x + 1) / 2; // ceil((w - 1 - x) / 2) for w - 1 - x >= -1
    if (w - 1 - x < 0)
        lo = 0;
    long long hi = (w - 1 + x) / 2;
    lo = std::max<long long>(lo, 0);
    hi = std::min<long long>(hi, w - 1);
    return Span{static_cast<int>(lo), static_cast<int>(hi)};
}
} // namespace ellipse_detail

// The ellipse that fills the box: every pixel whose center is inside it.
template <class Sink>
void fillEllipse(Sink& sink, const IRect& r, const IRect& clip)
{
    const IRect b = limited(r);
    if (b.empty())
        return;
    const IRect visible = b.intersect(clip);
    for (int y = visible.y0; y < visible.y1; ++y)
    {
        const ellipse_detail::Span s = ellipse_detail::span(b.width(), b.height(), y - b.y0);
        for (int x = std::max(b.x0 + s.a, visible.x0); x <= std::min(b.x0 + s.b, visible.x1 - 1); ++x)
            sink.plot(x, y, 255);
    }
}

// The outline of the ellipse: the pixels of the filled ellipse that touch the
// outside (a 4-connected neighbor that is not in it), which is a closed line one
// pixel thick, with the stamp pressed on each. Does nothing for an empty box.
template <class Sink>
void outlineEllipse(Sink& sink, const Stamp& st, const IRect& r, const IRect& clip)
{
    using ellipse_detail::Span;
    const IRect b = limited(r);
    if (b.empty())
        return;
    const long long w = b.width(), h = b.height();
    // Rows that can reach the clip: the stamp reaches `left` up and `right` down.
    const int firstRow = std::max(b.y0, clip.y0 - st.right()), lastRow = std::min(b.y1, clip.y1 + st.left() + 1);
    // The ring is walked in two passes, the left side of every row and then the right side,
    // so that each pass is one chain of neighboring pixels and the stamp is pressed cheaply.
    for (int pass = 0; pass < 2; ++pass)
    {
        Stamper<Sink> stamper(sink, st, clip);
        for (int y = firstRow; y < lastRow; ++y)
        {
            const long long row = y - b.y0;
            const Span s = ellipse_detail::span(w, h, row);
            if (s.empty())
                continue;
            const Span up = ellipse_detail::span(w, h, row - 1), down = ellipse_detail::span(w, h, row + 1);
            // The pixels with both vertical neighbors and both horizontal neighbors inside.
            int ia = s.a + 1, ib = s.b - 1;
            if (up.empty() || down.empty())
                ia = 1, ib = 0;
            else
                ia = std::max({ia, up.a, down.a}), ib = std::min({ib, up.b, down.b});
            auto run = [&](int from, int to)
            {
                for (int x = from; x <= to; ++x)
                    stamper.press(b.x0 + x, y);
            };
            if (ia > ib)
            {
                if (pass == 0)
                    run(s.a, s.b); // no inside on this row: all of it is ring
            }
            else if (pass == 0)
                run(s.a, ia - 1);
            else
                run(ib + 1, s.b);
        }
    }
}

} // namespace raster
