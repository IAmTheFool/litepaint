#pragma once
#include <algorithm>

// A box of whole pixels, half-open: it holds the pixels x0 <= x < x1 and
// y0 <= y < y1, so its width is x1 - x0 and two boxes that share an edge do not
// overlap. A box with x1 <= x0 or y1 <= y0 is empty, whatever else it holds.
// Coordinates are document units (one unit is one pixel of the picture).
struct IRect
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;

    constexpr bool empty() const { return x1 <= x0 || y1 <= y0; }
    constexpr int width() const { return x1 > x0 ? x1 - x0 : 0; }
    constexpr int height() const { return y1 > y0 ? y1 - y0 : 0; }
    constexpr bool contains(int x, int y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }

    // The pixels in both boxes. An empty result is the box {0, 0, 0, 0}, never a
    // box with its corners the wrong way round.
    constexpr IRect intersect(const IRect& o) const
    {
        const IRect r{std::max(x0, o.x0), std::max(y0, o.y0), std::min(x1, o.x1), std::min(y1, o.y1)};
        return r.empty() ? IRect{} : r;
    }

    // The smallest box that holds both. An empty box adds nothing.
    constexpr IRect united(const IRect& o) const
    {
        if (empty())
            return o.empty() ? IRect{} : o;
        if (o.empty())
            return *this;
        return IRect{std::min(x0, o.x0), std::min(y0, o.y0), std::max(x1, o.x1), std::max(y1, o.y1)};
    }

    // `m` more pixels on every side (fewer when m is negative). Empty stays empty.
    constexpr IRect grown(int m) const
    {
        if (empty())
            return IRect{};
        const IRect r{x0 - m, y0 - m, x1 + m, y1 + m};
        return r.empty() ? IRect{} : r;
    }

    friend constexpr bool operator==(const IRect& a, const IRect& b)
    {
        // Every empty box is the same box.
        if (a.empty() && b.empty())
            return true;
        return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1;
    }
};
