#pragma once
#include <cstddef>
#include <utility>
#include <vector>
#include "core/raster/bitmap.hpp"
#include "core/raster/blend.hpp"

namespace raster
{

// Flood fill by scanline runs, without recursion (so a big picture cannot overflow
// the stack): take a seed, grow it left and right to the whole horizontal run of
// pixels that have EXACTLY the seed pixel's color (all fully transparent pixels count as one color), report that run, then look at
// the rows above and below it and seed every separate run of matching pixels
// there. Contiguity is 4-way: a pixel joins through a shared EDGE, never a corner,
// so a fill does not leak through a diagonal gap.
//
// Reports sink.plot(x, y, 255) once for each pixel of the region and returns how
// many that was (0 when the seed is outside the picture). The sink may paint the
// bitmap it is reading from: a pixel is never looked at again after it was
// reported (a mask of reported pixels, one bit each, sees to that), and pixels not
// yet reported are not touched by the sink.
template <class Sink>
std::size_t floodFill(const Bitmap& bm, int seedX, int seedY, Sink& sink)
{
    if (!bm.contains(seedX, seedY))
        return 0;
    const int w = bm.width(), h = bm.height();
    const Rgba8 target = bm.at(seedX, seedY);
    std::vector<bool> done(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), false);
    auto index = [w](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x); };
    auto open = [&](int x, int y) { return !done[index(x, y)] && raster::sameColor(bm.at(x, y), target); };

    std::size_t count = 0;
    std::vector<std::pair<int, int>> seeds{{seedX, seedY}};
    while (!seeds.empty())
    {
        const auto [sx, sy] = seeds.back();
        seeds.pop_back();
        if (!open(sx, sy))
            continue;
        int l = sx, r = sx;
        while (l > 0 && open(l - 1, sy))
            --l;
        while (r + 1 < w && open(r + 1, sy))
            ++r;
        for (int x = l; x <= r; ++x)
        {
            done[index(x, sy)] = true;
            sink.plot(x, sy, std::uint8_t{255});
        }
        count += static_cast<std::size_t>(r - l + 1);
        for (const int ny : {sy - 1, sy + 1})
        {
            if (ny < 0 || ny >= h)
                continue;
            bool inRun = false;
            for (int x = l; x <= r; ++x)
            {
                const bool match = open(x, ny);
                if (match && !inRun)
                    seeds.emplace_back(x, ny);
                inRun = match;
            }
        }
    }
    return count;
}

} // namespace raster
