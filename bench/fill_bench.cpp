// How long does a fill on 4096 x 4096 take?  Standalone, no window.
// Build: g++ -std=c++23 -O2 -Isrc bench/fill_bench.cpp $(find src/core -name '*.cpp') -pthread
#include <chrono>
#include <cstdio>
#include <functional>
#include <vector>
#include "core/document/artwork.hpp"
#include "core/document/painter.hpp"
#include "core/raster/flood_fill.hpp"

using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }

struct CountSink { std::size_t n = 0; void plot(int, int, std::uint8_t) { ++n; } };

static void prepare(Bitmap& bm, const char* kind)
{
    const int w = bm.width(), h = bm.height();
    bm.fill(Rgba8{255, 255, 255, 255});
    std::uint32_t s = 12345;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            bool black = false;
            if (kind[0] == 'c') black = y > 0 && (x & 1) == 1;                                // comb: white columns joined by row 0
            else if (kind[0] == 'n') { s = s * 1664525u + 1013904223u; black = (s >> 24) < 77; } // noise, 30% black (white percolates)
            else if (kind[0] == 's') black = (y % 4) == 2 && x != ((y / 4) % 2 == 0 ? 0 : w - 1); // serpentine: 1024 corridors, one long path

            if (black) bm.at(x, y) = Rgba8{0, 0, 0, 255};
        }
}

int main()
{
    const int N = 4096;
    for (const char* kind : {"blank", "comb", "noise30", "serpentine"})
    {
        Artwork art(N, N);
        prepare(const_cast<Bitmap&>(art.bitmap()), kind);   // direct fill of the page, no history
        const Rgba8 red{255, 0, 0, 255};
        // 1) bare floodFill into a counting sink
        int sx = 0, sy = 0;
        if (kind[0] == 'n') // find a seed inside the big white region
            for (int k = 0; k < 400; ++k) { CountSink c; int x = (k * 977) % N, y = (k * 1291) % N; if (raster::floodFill(art.bitmap(), x, y, c) > 1000000 && art.bitmap().at(x, y).r == 255) { sx = x; sy = y; break; } }
        double bare = 1e9; std::size_t cnt = 0;
        for (int r = 0; r < 3; ++r) { CountSink s; auto t = Clock::now(); cnt = raster::floodFill(art.bitmap(), sx, sy, s); bare = std::min(bare, ms(t)); }
        // 2) the whole tool path: beginEdit, Painter, commitEdit (what FillTool does)
        auto t = Clock::now();
        art.beginEdit();
        { Painter p(art, red); p.draw([&](Painter& sink) { raster::floodFill(art.bitmap(), sx, sy, sink); }); }
        double fillMs = ms(t);
        art.commitEdit();
        double total = ms(t);
        std::printf("%-8s region=%9zu px   bare floodFill %8.1f ms   fill+Painter %8.1f ms   with commit %8.1f ms\n",
                    kind, cnt, bare, fillMs, total);
    }
}
