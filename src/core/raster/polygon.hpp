#pragma once
#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>
#include "core/geometry/irect.hpp"
#include "core/raster/lines.hpp"
#include "core/raster/stamp.hpp"

namespace raster
{

// A corner of a polygon: a whole pixel.
struct Vertex
{
    int x = 0, y = 0;
};

// Presses the stamp along every edge, including the one from the last corner back
// to the first.
template <class Sink>
void strokePolygon(Sink& sink, const Stamp& st, std::span<const Vertex> p, const IRect& clip)
{
    for (std::size_t i = 0; i < p.size(); ++i)
    {
        const Vertex a = p[i], b = p[(i + 1) % p.size()];
        stampLine(sink, st, a.x, a.y, b.x, b.y, clip);
    }
}

// Scanline fill with the NON-ZERO rule. For each row: find where the edges cross
// it, sort the crossings, and walk left to right adding +1 for an edge going down
// and -1 for one going up; wherever that sum is not zero we are inside. A pixel is
// filled when its center is inside or on the edge. Crossings are exact fractions,
// so nothing depends on floating point. Rows are half open (an edge owns its top
// end, not its bottom one), so a corner is never counted twice; the bottom row of
// a shape therefore comes from its outline.
template <class Sink>
void fillPolygon(Sink& sink, std::span<const Vertex> p, const IRect& clip)
{
    if (p.size() < 3)
        return;
    struct Cross
    {
        long long num, den; // x = num / den, den > 0
        int dir;
    };
    int top = p[0].y, bottom = p[0].y;
    for (const Vertex v : p)
    {
        top = std::min(top, v.y);
        bottom = std::max(bottom, v.y);
    }
    std::vector<Cross> row;
    for (int y = std::max(top, clip.y0); y < std::min(bottom, clip.y1); ++y)
    {
        row.clear();
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            Vertex a = p[i], b = p[(i + 1) % p.size()];
            int dir = 1;
            if (a.y > b.y)
            {
                std::swap(a, b);
                dir = -1;
            }
            if (y < a.y || y >= b.y)
                continue;
            const long long den = b.y - a.y;
            row.push_back({a.x * den + static_cast<long long>(y - a.y) * (b.x - a.x), den, dir});
        }
        std::sort(row.begin(), row.end(), [](const Cross& l, const Cross& r) { return l.num * r.den < r.num * l.den; });
        int winding = 0;
        for (std::size_t i = 0; i + 1 < row.size(); ++i)
        {
            winding += row[i].dir;
            if (winding == 0)
                continue;
            auto floorOf = [](long long n, long long d) { return n >= 0 ? n / d : -((-n + d - 1) / d); };
            const long long from = -floorOf(-row[i].num, row[i].den); // ceil
            const long long to = floorOf(row[i + 1].num, row[i + 1].den);
            for (long long x = std::max<long long>(from, clip.x0); x <= std::min<long long>(to, clip.x1 - 1); ++x)
                sink.plot(static_cast<int>(x), y, 255);
        }
    }
}

} // namespace raster
