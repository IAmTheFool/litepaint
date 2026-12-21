// the run-based fill. raster::floodFill hands a sink whole runs when the sink
// has plotRun(), and Painter::plotRun paints them with block operations; both must give exactly
// what the one-pixel calls give. Headers: core/raster/flood_fill.hpp, core/document/painter.hpp.

namespace
{
// A sink with only plot(): floodFill and Painter then take the one-pixel path.
struct PixelOnlyPainter
{
    Painter& p;
    void plot(int x, int y, std::uint8_t c) { p.plot(x, y, c); }
};

// Which pixels were reported, by either call.
struct MarkSink
{
    int w;
    std::vector<int> hits;
    bool runs;
    MarkSink(int width, int height, bool useRuns) : w(width), hits(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0), runs(useRuns) {}
    void plot(int x, int y, std::uint8_t) { ++hits[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]; }
};
struct MarkRunSink : MarkSink
{
    using MarkSink::MarkSink;
    void plotRun(int y, int x0, int x1)
    {
        for (int x = x0; x < x1; ++x)
            plot(x, y, 255);
    }
};

// Walls (black) on about a quarter of the pixels, white elsewhere, and a few "transparent" pixels
// of different RGB that raster::sameColor counts as one color.
Bitmap noisyPicture(int w, int h, std::uint32_t seed)
{
    Bitmap bm(w, h, Rgba8{255, 255, 255, 255});
    std::uint32_t s = seed;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            s = s * 1664525u + 1013904223u;
            const unsigned v = s >> 24;
            if (v < 64)
                bm.at(x, y) = Rgba8{0, 0, 0, 255};
            else if (v < 70)
                bm.at(x, y) = Rgba8{10, 20, 30, 0};
            else if (v < 76)
                bm.at(x, y) = Rgba8{200, 100, 50, 0};
        }
    return bm;
}

// The obvious fill: a queue, one pixel at a time, 4-connected, raster::sameColor.
std::vector<int> referenceRegion(const Bitmap& bm, int sx, int sy)
{
    const int w = bm.width(), h = bm.height();
    std::vector<int> in(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
    const Rgba8 target = bm.at(sx, sy);
    std::vector<std::pair<int, int>> q{{sx, sy}};
    in[static_cast<std::size_t>(sy) * static_cast<std::size_t>(w) + static_cast<std::size_t>(sx)] = 1;
    for (std::size_t i = 0; i < q.size(); ++i)
    {
        const auto [x, y] = q[i];
        for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}})
        {
            const int nx = x + dx, ny = y + dy;
            if (!bm.contains(nx, ny))
                continue;
            int& flag = in[static_cast<std::size_t>(ny) * static_cast<std::size_t>(w) + static_cast<std::size_t>(nx)];
            if (flag == 0 && raster::sameColor(bm.at(nx, ny), target))
            {
                flag = 1;
                q.emplace_back(nx, ny);
            }
        }
    }
    return in;
}

bool samePixels(const Bitmap& a, const Bitmap& b)
{
    if (a.width() != b.width() || a.height() != b.height())
        return false;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (!(a.at(x, y) == b.at(x, y)))
                return false;
    return true;
}

// Fills the same picture twice, once through the one-pixel path and once through runs, with the
// same painter setup, and says whether pixels, painted box and the undo all agree.
// `warmUp` first paints a translucent band through the painter, so some pixels already carry coverage.
bool fillPathsAgree(Rgba8 color, PaintMode mode, bool warmUp, std::uint32_t seed)
{
    const Bitmap start = noisyPicture(300, 270, seed);
    Artwork a(300, 270), b(300, 270);
    const_cast<Bitmap&>(a.bitmap()) = start;
    const_cast<Bitmap&>(b.bitmap()) = start;
    int sx = 0, sy = 0;
    for (int y = 0; y < 270; ++y) // a white seed
        for (int x = 0; x < 300; ++x)
            if (start.at(x, y) == Rgba8{255, 255, 255, 255} && sx == 0 && sy == 0 && x > 40 && y > 40)
            {
                sx = x;
                sy = y;
            }
    a.beginEdit();
    b.beginEdit();
    Painter pa(a, color, mode), pb(b, color, mode);
    if (warmUp)
        for (Painter* p : {&pa, &pb})
            p->draw([&](Painter& s)
                    {
                        for (int y = 100; y < 160; ++y)
                            for (int x = 90; x < 230; ++x)
                                s.plot(x, y, static_cast<std::uint8_t>(40 + (x + y) % 200));
                    });
    pa.draw([&](Painter& s)
            {
                PixelOnlyPainter one{s};
                raster::floodFill(a.bitmap(), sx, sy, one);
            });
    pb.draw([&](Painter& s) { raster::floodFill(b.bitmap(), sx, sy, s); });
    bool now = samePixels(a.bitmap(), b.bitmap()) && pa.painted() == pb.painted();
    // What the fill left in the painter (the largest coverage each pixel got) must be the same too:
    // a weaker coat over it changes nothing, and taking part of the stroke off restores the same pixels.
    for (Painter* p : {&pa, &pb})
        p->draw([&](Painter& s)
                {
                    for (int y = 60; y < 200; ++y)
                        for (int x = 20; x < 280; ++x)
                            s.plot(x, y, static_cast<std::uint8_t>(30 + (x * 7 + y) % 220));
                });
    now = now && samePixels(a.bitmap(), b.bitmap());
    pa.restore(IRect{100, 100, 220, 180});
    pb.restore(IRect{100, 100, 220, 180});
    now = now && samePixels(a.bitmap(), b.bitmap()) && pa.painted() == pb.painted();
    a.commitEdit();
    b.commitEdit();
    const bool done = samePixels(a.bitmap(), b.bitmap());
    const bool undone = a.undo() && b.undo() && samePixels(a.bitmap(), b.bitmap()) && samePixels(a.bitmap(), start);
    return now && done && undone;
}
} // namespace

TEST_CASE("floodFill reports exactly the region a plain queue fill finds, by pixel or by run", "[raster][fill][runs]")
{
    for (std::uint32_t seed : {1u, 2u, 3u, 99u})
    {
        const Bitmap bm = noisyPicture(150, 90, seed);
        for (const auto& [sx, sy] : {std::pair{0, 0}, std::pair{75, 45}, std::pair{149, 89}, std::pair{10, 80}})
        {
            const std::vector<int> want = referenceRegion(bm, sx, sy);
            MarkSink one(150, 90, false);
            MarkRunSink runs(150, 90, true);
            const std::size_t n1 = raster::floodFill(bm, sx, sy, one);
            const std::size_t n2 = raster::floodFill(bm, sx, sy, runs);
            std::size_t expected = 0;
            for (int v : want)
                expected += static_cast<std::size_t>(v);
            REQUIRE(n1 == expected);
            REQUIRE(n2 == expected);
            REQUIRE(one.hits == want);  // every pixel of the region exactly once, none outside
            REQUIRE(runs.hits == want);
        }
    }
}

TEST_CASE("floodFill counts all fully transparent pixels as one color, in runs too", "[raster][fill][runs]")
{
    Bitmap bm(6, 1, Rgba8{255, 255, 255, 255});
    bm.at(1, 0) = Rgba8{10, 20, 30, 0};
    bm.at(2, 0) = Rgba8{200, 100, 50, 0};
    bm.at(3, 0) = Rgba8{0, 0, 0, 0};
    MarkRunSink s(6, 1, true);
    REQUIRE(raster::floodFill(bm, 2, 0, s) == 3u);
    REQUIRE(s.hits == std::vector<int>{0, 1, 1, 1, 0, 0});
}

TEST_CASE("A fill through Painter::plotRun gives the pixels, painted box and undo of the one-pixel path", "[fill][painter][runs]")
{
    for (std::uint32_t seed : {5u, 6u, 7u})
    {
        REQUIRE(fillPathsAgree(Rgba8{255, 0, 0, 255}, PaintMode::Over, false, seed));   // opaque: the block path
        REQUIRE(fillPathsAgree(Rgba8{255, 0, 0, 255}, PaintMode::Over, true, seed));    // some pixels already painted
        REQUIRE(fillPathsAgree(Rgba8{0, 80, 255, 120}, PaintMode::Over, false, seed));  // translucent
        REQUIRE(fillPathsAgree(Rgba8{0, 80, 255, 120}, PaintMode::Over, true, seed));
        REQUIRE(fillPathsAgree(Rgba8{0, 0, 0, 255}, PaintMode::Erase, false, seed));    // the eraser's mode
        REQUIRE(fillPathsAgree(Rgba8{0, 0, 0, 255}, PaintMode::Erase, true, seed));
    }
}

TEST_CASE("Painter::plotRun clips to the picture and ignores a row outside it", "[painter][runs]")
{
    Artwork a(200, 130);
    a.beginEdit();
    Painter p(a, Rgba8{255, 0, 0, 255});
    p.draw([&](Painter& s)
           {
               s.plotRun(-1, 0, 50);    // above
               s.plotRun(130, 0, 50);   // below
               s.plotRun(5, -30, 3);    // starts left of the picture
               s.plotRun(6, 190, 400);  // ends right of the picture
               s.plotRun(7, 20, 20);    // empty
               s.plotRun(8, 127, 129);  // across a chunk border
           });
    a.commitEdit();
    REQUIRE(a.bitmap().at(0, 5) == Rgba8{255, 0, 0, 255});
    REQUIRE(a.bitmap().at(2, 5) == Rgba8{255, 0, 0, 255});
    REQUIRE(a.bitmap().at(3, 5) == kPageColor);
    REQUIRE(a.bitmap().at(199, 6) == Rgba8{255, 0, 0, 255});
    REQUIRE(a.bitmap().at(189, 6) == kPageColor);
    REQUIRE(a.bitmap().at(127, 8) == Rgba8{255, 0, 0, 255});
    REQUIRE(a.bitmap().at(128, 8) == Rgba8{255, 0, 0, 255});
    REQUIRE(a.bitmap().at(126, 8) == kPageColor);
    REQUIRE(a.bitmap().at(20, 7) == kPageColor);
}
