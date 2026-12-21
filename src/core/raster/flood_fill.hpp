#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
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
// many that was (0 when the seed is outside the picture). A sink that also has
// plotRun(y, x0, x1) is given each horizontal run in one call instead (x1 is one past
// the last pixel); it must mean the same as plot(x, y, 255) for x0 <= x < x1. The sink
// may paint the bitmap it is reading from: a pixel is never looked at again after it
// was reported (a mask of reported pixels, one byte each, sees to that), and pixels
// not yet reported are not touched by the sink.
//
// Speed: rows are read through pointers, the mask is bytes rather
// than the bit-packed std::vector<bool>, and a run is reported whole.
template <class Sink>
std::size_t floodFill(const Bitmap& bm, int seedX, int seedY, Sink& sink)
{
    if (!bm.contains(seedX, seedY))
        return 0;
    const int w = bm.width(), h = bm.height();
    const Rgba8 target = bm.at(seedX, seedY);
    // sameColor(p, target): equal, or both fully transparent.
    const bool targetClear = target.a == 0;
    auto matches = [&](const Rgba8& p) { return p == target || (targetClear && p.a == 0); };
    std::vector<std::uint8_t> done(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);

    std::size_t count = 0;
    std::vector<std::pair<int, int>> seeds{{seedX, seedY}};
    while (!seeds.empty())
    {
        const auto [sx, sy] = seeds.back();
        seeds.pop_back();
        const Rgba8* row = bm.row(sy);
        std::uint8_t* mask = done.data() + static_cast<std::size_t>(sy) * static_cast<std::size_t>(w);
        if (mask[sx] || !matches(row[sx]))
            continue;
        int l = sx, r = sx;
        while (l > 0 && !mask[l - 1] && matches(row[l - 1]))
            --l;
        while (r + 1 < w && !mask[r + 1] && matches(row[r + 1]))
            ++r;
        const std::size_t runLen = static_cast<std::size_t>(r) - static_cast<std::size_t>(l) + 1;
        std::memset(mask + l, 1, runLen);
        if constexpr (requires { sink.plotRun(sy, l, r + 1); })
            sink.plotRun(sy, l, r + 1);
        else
            for (int x = l; x <= r; ++x)
                sink.plot(x, sy, std::uint8_t{255});
        count += runLen;
        for (const int ny : {sy - 1, sy + 1})
        {
            if (ny < 0 || ny >= h)
                continue;
            // Read after the sink has painted: a painted pixel is in the mask, which is
            // looked at first, so its new color is never compared.
            const Rgba8* nrow = bm.row(ny);
            const std::uint8_t* nmask = done.data() + static_cast<std::size_t>(ny) * static_cast<std::size_t>(w);
            bool inRun = false;
            for (int x = l; x <= r; ++x)
            {
                const bool match = !nmask[x] && matches(nrow[x]);
                if (match && !inRun)
                    seeds.emplace_back(x, ny);
                inRun = match;
            }
        }
    }
    return count;
}

} // namespace raster
