// The raster engine: IRect, Bitmap, blending, stamps, lines and the rectangle and ellipse
// rasterizers (core/geometry/irect.hpp, core/raster/). All of it is integer arithmetic.
//
// Helpers (anonymous namespace, names start with rt): RtSink collects the pixels a raster
// function reports; rtImage is a bitmap with a different value in every pixel.
namespace
{
struct RtSink
{
    std::map<std::pair<int, int>, int> px; // (x, y) -> largest coverage reported
    int calls = 0;
    void plot(int x, int y, std::uint8_t cov)
    {
        ++calls;
        int& v = px[{x, y}];
        v = std::max<int>(v, cov);
    }
    bool has(int x, int y) const { return px.count({x, y}) != 0; }
    int cov(int x, int y) const { return has(x, y) ? px.at({x, y}) : 0; }
    int count() const { return static_cast<int>(px.size()); }
};

Bitmap rtImage(int w, int h)
{
    Bitmap b(w, h, Rgba8{0, 0, 0, 255});
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            b.at(x, y) = Rgba8{static_cast<std::uint8_t>(x * 7 + 1), static_cast<std::uint8_t>(y * 5 + 2),
                               static_cast<std::uint8_t>(x + y), 255};
    return b;
}

const IRect kRtBig{-100000, -100000, 100000, 100000};
} // namespace

// ---- IRect ----

TEST_CASE("IRect is half-open and every empty box is equal", "[raster]")
{
    const IRect r{2, 3, 5, 7};
    REQUIRE(r.width() == 3);
    REQUIRE(r.height() == 4);
    REQUIRE(r.contains(2, 3));
    REQUIRE(r.contains(4, 6));
    REQUIRE_FALSE(r.contains(5, 6));
    REQUIRE_FALSE(r.contains(4, 7));
    REQUIRE(IRect{}.empty());
    REQUIRE(IRect{5, 5, 5, 9}.empty());
    REQUIRE(IRect{5, 5, 2, 9}.empty());
    REQUIRE(IRect{5, 5, 2, 9}.width() == 0);
    REQUIRE(IRect{9, 9, 1, 1} == IRect{});
}

TEST_CASE("IRect intersect gives the common pixels, or the empty box", "[raster]")
{
    REQUIRE(IRect{0, 0, 10, 10}.intersect(IRect{5, 5, 20, 20}) == IRect{5, 5, 10, 10});
    REQUIRE(IRect{0, 0, 10, 10}.intersect(IRect{10, 0, 20, 10}).empty()); // they only share an edge
    REQUIRE(IRect{0, 0, 10, 10}.intersect(IRect{3, 3, 4, 4}) == IRect{3, 3, 4, 4});
    const IRect none = IRect{0, 0, 2, 2}.intersect(IRect{5, 5, 9, 9});
    REQUIRE(none.empty());
    REQUIRE(none.x1 == 0);
    REQUIRE(none.y1 == 0); // never a box with its corners the wrong way round
}

TEST_CASE("IRect united grows to hold both and ignores an empty box", "[raster]")
{
    REQUIRE(IRect{0, 0, 2, 2}.united(IRect{5, 6, 7, 9}) == IRect{0, 0, 7, 9});
    REQUIRE(IRect{}.united(IRect{3, 3, 4, 4}) == IRect{3, 3, 4, 4});
    REQUIRE(IRect{3, 3, 4, 4}.united(IRect{}) == IRect{3, 3, 4, 4});
    REQUIRE(IRect{}.united(IRect{}).empty());
    REQUIRE(IRect{3, 3, 4, 4}.united(IRect{8, 8, 8, 20}) == IRect{3, 3, 4, 4}); // the second one is empty
}

TEST_CASE("IRect grown moves every side, and an empty box stays empty", "[raster]")
{
    REQUIRE(IRect{4, 4, 8, 8}.grown(2) == IRect{2, 2, 10, 10});
    REQUIRE(IRect{4, 4, 8, 8}.grown(-1) == IRect{5, 5, 7, 7});
    REQUIRE(IRect{4, 4, 8, 8}.grown(-2).empty());
    REQUIRE(IRect{}.grown(5).empty());
}

// ---- Bitmap ----

TEST_CASE("Bitmap starts empty, and a size that is not positive makes the empty bitmap", "[raster]")
{
    REQUIRE(Bitmap{}.empty());
    REQUIRE(Bitmap{}.width() == 0);
    REQUIRE(Bitmap(0, 5, Rgba8{}).empty());
    REQUIRE(Bitmap(5, 0, Rgba8{}).empty());
    REQUIRE(Bitmap(-3, 4, Rgba8{}).empty());
    REQUIRE(Bitmap(-3, 4, Rgba8{}).height() == 0); // not 4: an empty bitmap is 0 x 0
    REQUIRE(Bitmap(5, 4, Rgba8{}).bounds() == IRect{0, 0, 5, 4});
}

TEST_CASE("Bitmap holds width x height pixels of the fill color, 4 bytes each", "[raster]")
{
    const Bitmap b(7, 3, Rgba8{10, 20, 30, 40});
    REQUIRE(b.width() == 7);
    REQUIRE(b.height() == 3);
    REQUIRE(b.byteSize() == 7uz * 3uz * 4uz);
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 7; ++x)
            REQUIRE(b.at(x, y) == Rgba8{10, 20, 30, 40});
}

TEST_CASE("Bitmap at is row-major from the top-left and get() clips", "[raster]")
{
    Bitmap b = rtImage(5, 4);
    REQUIRE(b.row(2)[3] == b.at(3, 2));
    REQUIRE(b.data() + (std::ptrdiff_t{2} * 5 + 3) == &b.at(3, 2)); // no padding between rows
    REQUIRE(b.get(4, 3) == b.at(4, 3));
    REQUIRE(b.get(-1, 0) == Rgba8{0, 0, 0, 0});
    REQUIRE(b.get(0, 4) == Rgba8{0, 0, 0, 0});
    REQUIRE(b.contains(4, 3));
    REQUIRE_FALSE(b.contains(5, 3));
}

TEST_CASE("Bitmap fillRect clips to the bitmap", "[raster]")
{
    Bitmap b(6, 6, Rgba8{0, 0, 0, 255});
    b.fillRect(IRect{-3, 2, 3, 100}, Rgba8{9, 9, 9, 255});
    for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 6; ++x)
            REQUIRE((b.at(x, y).r == 9) == (x < 3 && y >= 2));
    Bitmap c(4, 4, Rgba8{1, 1, 1, 1});
    c.fillRect(IRect{10, 10, 20, 20}, Rgba8{2, 2, 2, 2}); // entirely outside
    REQUIRE(c == Bitmap(4, 4, Rgba8{1, 1, 1, 1}));
}

TEST_CASE("Bitmap extract copies a rectangle and clips the request first", "[raster]")
{
    const Bitmap b = rtImage(8, 8);
    const Bitmap in = b.extract(IRect{2, 3, 5, 6});
    REQUIRE(in.width() == 3);
    REQUIRE(in.height() == 3);
    REQUIRE(in.at(0, 0) == b.at(2, 3));
    REQUIRE(in.at(2, 2) == b.at(4, 5));

    const Bitmap edge = b.extract(IRect{6, 6, 20, 20}); // hangs over the corner
    REQUIRE(edge.width() == 2);
    REQUIRE(edge.height() == 2);
    REQUIRE(edge.at(1, 1) == b.at(7, 7));

    REQUIRE(b.extract(IRect{20, 20, 30, 30}).empty());
    REQUIRE(b.extract(IRect{}).empty());
    REQUIRE(b.extract(IRect{-5, -5, 100, 100}) == b); // the whole thing
}

TEST_CASE("Bitmap blit replaces the pixels under it and drops what is outside", "[raster]")
{
    Bitmap b(6, 6, Rgba8{0, 0, 0, 255});
    const Bitmap patch(3, 3, Rgba8{200, 0, 0, 255});
    b.blit(patch, 2, 2);
    REQUIRE(b.at(2, 2).r == 200);
    REQUIRE(b.at(4, 4).r == 200);
    REQUIRE(b.at(5, 5).r == 0);
    REQUIRE(b.at(1, 1).r == 0);

    Bitmap c(4, 4, Rgba8{0, 0, 0, 255});
    c.blit(patch, -1, 3); // hangs over the left edge and the bottom
    REQUIRE(c.at(0, 3).r == 200);
    REQUIRE(c.at(1, 3).r == 200);
    REQUIRE(c.at(2, 3).r == 0);
    REQUIRE(c.at(0, 2).r == 0);

    Bitmap d(4, 4, Rgba8{1, 2, 3, 4});
    d.blit(patch, 50, 50);
    d.blit(Bitmap{}, 1, 1);
    REQUIRE(d == Bitmap(4, 4, Rgba8{1, 2, 3, 4}));
}

TEST_CASE("Bitmap extract then blit puts the same pixels back", "[raster]")
{
    Bitmap b = rtImage(20, 12);
    const Bitmap before = b;
    const Bitmap chunk = b.extract(IRect{3, 2, 14, 9});
    b.fillRect(IRect{3, 2, 14, 9}, Rgba8{0, 0, 0, 0});
    REQUIRE_FALSE(b == before);
    b.blit(chunk, 3, 2);
    REQUIRE(b == before);
}

TEST_CASE("Bitmap copyRect copies inside the bitmap, overlap included", "[raster]")
{
    // Overlapping in every direction: the result must be as if the source had been copied out first.
    for (const auto& move : {std::pair{2, 0}, std::pair{-2, 0}, std::pair{0, 2}, std::pair{0, -2}, std::pair{3, 3},
                             std::pair{-3, -3}, std::pair{3, -3}, std::pair{-3, 3}})
    {
        Bitmap b = rtImage(16, 16);
        Bitmap expect = b;
        const IRect src{4, 4, 11, 11};
        expect.blit(b.extract(src), 4 + move.first, 4 + move.second);
        b.copyRect(src, 4 + move.first, 4 + move.second);
        REQUIRE(b == expect);
    }
}

TEST_CASE("Bitmap copyRect clips both the source and the destination", "[raster]")
{
    std::mt19937 rng(7);
    auto pick = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    for (int n = 0; n < 400; ++n)
    {
        Bitmap b = rtImage(13, 9);
        Bitmap expect = b;
        const IRect src{pick(-6, 14), pick(-6, 10), pick(-6, 20), pick(-6, 14)};
        const int dx = pick(-15, 15), dy = pick(-12, 12);
        // The meaning of a copy: what is inside the bitmap of the source lands where it would
        // have landed had the whole source moved.
        const IRect from = b.bounds().intersect(src);
        expect.blit(b.extract(from), dx + (from.x0 - src.x0), dy + (from.y0 - src.y0));
        b.copyRect(src, dx, dy);
        REQUIRE(b == expect);
    }
}

TEST_CASE("Bitmap converts to and from the RGBA bytes of the ports", "[raster]")
{
    const Bitmap b = rtImage(5, 3);
    const RasterImage img = b.toImage();
    REQUIRE(img.valid());
    REQUIRE(img.width == 5);
    REQUIRE(img.rgba[(2 * 5 + 3) * 4 + 0] == b.at(3, 2).r);
    REQUIRE(img.rgba[(2 * 5 + 3) * 4 + 3] == b.at(3, 2).a);
    REQUIRE(Bitmap::fromImage(img) == b);

    RasterImage bad = img;
    bad.rgba.pop_back();
    REQUIRE(Bitmap::fromImage(bad).empty());
    REQUIRE(Bitmap::fromImage(RasterImage{}).empty());
    REQUIRE_FALSE(Bitmap{}.toImage().valid());
}

TEST_CASE("Bitmap compares size and pixels, and copies are independent", "[raster]")
{
    Bitmap a = rtImage(4, 4);
    Bitmap b = a;
    REQUIRE(a == b);
    b.at(1, 1).r ^= 1;
    REQUIRE_FALSE(a == b);
    REQUIRE_FALSE(rtImage(4, 4) == rtImage(4, 5));
    REQUIRE_FALSE(rtImage(4, 4) == rtImage(2, 8)); // same pixel count, different shape
    REQUIRE(Bitmap{} == Bitmap{});
}

// ---- blend ----

TEST_CASE("raster div255 rounds to the nearest and is exact on multiples of 255", "[raster][blend]")
{
    for (int v = 0; v <= 255; ++v)
        REQUIRE(raster::div255(255 * v) == v);
    REQUIRE(raster::div255(127) == 0);
    REQUIRE(raster::div255(128) == 1);
    REQUIRE(raster::div255(255 * 255) == 255);
    // Never an exact tie: x / 255 has no fraction of 1/2, so every x rounds the same way as a real division.
    for (int x = 0; x <= 255 * 255; ++x)
        REQUIRE(raster::div255(x) == static_cast<int>(std::floor(static_cast<double>(x) / 255.0 + 0.5)));
}

TEST_CASE("raster mul255 and withCoverage scale by a fraction of 255", "[raster][blend]")
{
    REQUIRE(raster::mul255(255, 255) == 255);
    REQUIRE(raster::mul255(255, 0) == 0);
    REQUIRE(raster::mul255(0, 200) == 0);
    REQUIRE(raster::mul255(255, 128) == 128);
    REQUIRE(raster::mul255(100, 128) == 50); // 50.2
    REQUIRE(raster::withCoverage(Rgba8{1, 2, 3, 255}, 128) == Rgba8{1, 2, 3, 128});
    REQUIRE(raster::withCoverage(Rgba8{1, 2, 3, 200}, 255) == Rgba8{1, 2, 3, 200});
    REQUIRE(raster::withCoverage(Rgba8{1, 2, 3, 200}, 0).a == 0);
}

TEST_CASE("raster over: an opaque source replaces and a clear one changes nothing", "[raster][blend]")
{
    const Rgba8 dst{10, 20, 30, 255}, src{200, 100, 50, 255};
    REQUIRE(raster::over(dst, src) == src);
    REQUIRE(raster::over(dst, Rgba8{200, 100, 50, 0}) == dst);
    REQUIRE(raster::over(Rgba8{10, 20, 30, 77}, Rgba8{200, 100, 50, 0}) == Rgba8{10, 20, 30, 77});
    REQUIRE(raster::over(Rgba8{10, 20, 30, 77}, src) == src);
}

TEST_CASE("raster over gives known values on an opaque page", "[raster][blend]")
{
    const Rgba8 white{255, 255, 255, 255};
    REQUIRE(raster::over(white, Rgba8{0, 0, 0, 128}) == Rgba8{127, 127, 127, 255}); // 255 * 127 / 255, exactly
    REQUIRE(raster::over(Rgba8{0, 0, 255, 255}, Rgba8{255, 0, 0, 51}) == Rgba8{51, 0, 204, 255});
    REQUIRE(raster::over(Rgba8{0, 0, 0, 255}, Rgba8{255, 255, 255, 128}) == Rgba8{128, 128, 128, 255});
    REQUIRE(raster::over(white, Rgba8{0, 0, 0, 1}) == Rgba8{254, 254, 254, 255});
    REQUIRE(raster::over(white, Rgba8{0, 0, 0, 254}) == Rgba8{1, 1, 1, 255});
}

TEST_CASE("raster over onto transparent pixels keeps the source color", "[raster][blend]")
{
    REQUIRE(raster::over(Rgba8{0, 0, 0, 0}, Rgba8{90, 80, 70, 100}) == Rgba8{90, 80, 70, 100});
    REQUIRE(raster::over(Rgba8{0, 0, 0, 0}, Rgba8{9, 9, 9, 0}) == Rgba8{0, 0, 0, 0});
}

TEST_CASE("raster over equals the exact rule rounded once, half up, for every kind of pixel", "[raster][blend]")
{
    // The reference is the formula with rational arithmetic, rounded once with half going up.
    std::mt19937 rng(11);
    auto byte = [&] { return static_cast<std::uint8_t>(std::uniform_int_distribution<int>(0, 255)(rng)); };
    for (int n = 0; n < 20000; ++n)
    {
        const Rgba8 d{byte(), byte(), byte(), byte()}, s{byte(), byte(), byte(), byte()};
        const Rgba8 got = raster::over(d, s);
        const long long sa = s.a, da = d.a;
        const long long outA255 = sa * 255 + da * (255 - sa); // result alpha * 255
        if (sa == 0)
        {
            REQUIRE(got == d);
            continue;
        }
        if (sa == 255)
        {
            REQUIRE(got == s);
            continue;
        }
        const long long expectA = (2 * outA255 + 255) / (2LL * 255); // round half up of outA255 / 255
        REQUIRE(got.a == expectA);
        const std::array<std::pair<int, int>, 3> ch{{{s.r, d.r}, {s.g, d.g}, {s.b, d.b}}};
        const std::array<int, 3> have{got.r, got.g, got.b};
        for (std::size_t i = 0; i < 3; ++i)
        {
            const long long num = ch[i].first * sa * 255 + ch[i].second * da * (255 - sa);
            REQUIRE(have[i] == (2 * num + outA255) / (2 * outA255));
        }
    }
}

TEST_CASE("raster over keeps an opaque destination opaque and never leaves the channel range", "[raster][blend]")
{
    for (int a = 0; a <= 255; ++a)
        for (int v : {0, 1, 127, 128, 254, 255})
            REQUIRE(raster::over(Rgba8{static_cast<std::uint8_t>(v), 0, 255, 255},
                                 Rgba8{static_cast<std::uint8_t>(255 - v), 255, 0, static_cast<std::uint8_t>(a)})
                        .a == 255);
}

// ---- stamps ----

TEST_CASE("Stamp round: the pixels whose centers are inside the circle", "[raster][stamp]")
{
    REQUIRE(raster::Stamp::round(1).pixelCount() == 1);
    REQUIRE(raster::Stamp::round(2).pixelCount() == 4);
    REQUIRE(raster::Stamp::round(3).pixelCount() == 9);
    REQUIRE(raster::Stamp::round(4).pixelCount() == 12);
    REQUIRE(raster::Stamp::round(5).pixelCount() == 21);
    REQUIRE(raster::Stamp::round(0).size() == 1); // a size is at least 1
    REQUIRE(raster::Stamp::round(-4).pixelCount() == 1);
}

TEST_CASE("Stamp square covers every cell, with coverage 0 or 255 only", "[raster][stamp]")
{
    for (int s = 1; s <= 9; ++s)
        REQUIRE(raster::Stamp::square(s).pixelCount() == s * s);
    const raster::Stamp r = raster::Stamp::round(8);
    for (int j = 0; j < 8; ++j)
        for (int i = 0; i < 8; ++i)
            REQUIRE((r.at(i, j) == 0 || r.at(i, j) == 255));
}

TEST_CASE("Stamp round is mirror symmetric and grows with its size", "[raster][stamp]")
{
    int previous = 0;
    for (int s = 1; s <= 60; ++s)
    {
        const raster::Stamp st = raster::Stamp::round(s);
        for (int j = 0; j < s; ++j)
            for (int i = 0; i < s; ++i)
            {
                REQUIRE(st.at(i, j) == st.at(s - 1 - i, j));
                REQUIRE(st.at(i, j) == st.at(i, s - 1 - j));
                REQUIRE(st.at(i, j) == st.at(j, i));
            }
        REQUIRE(st.pixelCount() >= previous);
        previous = st.pixelCount();
        // About the area of the circle, pi / 4 * s^2 (within the pixels along its edge).
        const double area = 3.14159265 / 4.0 * s * s;
        REQUIRE(std::fabs(st.pixelCount() - area) <= 2.0 * s);
    }
}

TEST_CASE("Stamp is pressed on a center pixel: odd sizes are centered, even ones lean right and down", "[raster][stamp]")
{
    RtSink odd, even;
    raster::place(odd, raster::Stamp::square(3), 10, 20);
    raster::place(even, raster::Stamp::square(4), 10, 20);
    REQUIRE(odd.count() == 9);
    REQUIRE(odd.has(9, 19));
    REQUIRE(odd.has(11, 21));
    REQUIRE_FALSE(odd.has(12, 21));
    REQUIRE(even.count() == 16);
    REQUIRE(even.has(8, 18)); // left = 2
    REQUIRE(even.has(11, 21));
    REQUIRE_FALSE(even.has(12, 21));
    REQUIRE_FALSE(even.has(7, 18));
    REQUIRE(raster::Stamp::square(4).left() == 2);
    REQUIRE(raster::Stamp::square(4).right() == 1);
    REQUIRE(raster::Stamp::square(1).left() == 0);
}

TEST_CASE("stampOutside says whether a stamp can reach a box", "[raster][stamp]")
{
    const IRect clip{0, 0, 10, 10};
    const raster::Stamp s = raster::Stamp::square(5); // 2 before, 2 after
    REQUIRE_FALSE(raster::stampOutside(s, 5, 5, clip));
    REQUIRE_FALSE(raster::stampOutside(s, -2, 5, clip)); // its right edge is x = 0
    REQUIRE(raster::stampOutside(s, -3, 5, clip));
    REQUIRE_FALSE(raster::stampOutside(s, 11, 5, clip)); // its left edge is x = 9
    REQUIRE(raster::stampOutside(s, 12, 5, clip));
    REQUIRE(raster::stampOutside(s, 5, 12, clip));
}

// ---- lines ----

TEST_CASE("bresenham draws the classic line, both ends included", "[raster][lines]")
{
    std::vector<std::pair<int, int>> pts;
    raster::bresenham(0, 0, 5, 2, [&](int x, int y) { pts.emplace_back(x, y); });
    const std::vector<std::pair<int, int>> expect{{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}, {5, 2}};
    REQUIRE(pts == expect);

    pts.clear();
    raster::bresenham(3, 3, 3, 3, [&](int x, int y) { pts.emplace_back(x, y); });
    REQUIRE(pts.size() == 1); // a point is one pixel
}

TEST_CASE("bresenham: horizontal, vertical and diagonal lines are exact", "[raster][lines]")
{
    RtSink h, v, d;
    raster::bresenham(2, 5, 9, 5, [&](int x, int y) { h.plot(x, y, 255); });
    raster::bresenham(4, -3, 4, 3, [&](int x, int y) { v.plot(x, y, 255); });
    raster::bresenham(0, 0, 6, -6, [&](int x, int y) { d.plot(x, y, 255); });
    REQUIRE(h.count() == 8);
    for (int x = 2; x <= 9; ++x)
        REQUIRE(h.has(x, 5));
    REQUIRE(v.count() == 7);
    REQUIRE(d.count() == 7);
    for (int i = 0; i <= 6; ++i)
        REQUIRE(d.has(i, -i));
}

TEST_CASE("bresenham has no gaps, hits both ends and does not depend on the direction", "[raster][lines]")
{
    std::mt19937 rng(3);
    auto pick = [&] { return std::uniform_int_distribution<int>(-40, 40)(rng); };
    for (int n = 0; n < 500; ++n)
    {
        const int x0 = pick(), y0 = pick(), x1 = pick(), y1 = pick();
        RtSink fwd, back;
        raster::bresenham(x0, y0, x1, y1, [&](int x, int y) { fwd.plot(x, y, 255); });
        raster::bresenham(x1, y1, x0, y0, [&](int x, int y) { back.plot(x, y, 255); });
        REQUIRE(fwd.px == back.px); // the same pixels from either end
        REQUIRE(fwd.has(x0, y0));
        REQUIRE(fwd.has(x1, y1));
        REQUIRE(fwd.count() == std::max(std::abs(x1 - x0), std::abs(y1 - y0)) + 1);
        // Every pixel has a neighbor (8-way) in the line, except that a one-pixel line has none to need.
        for (const auto& [p, c] : fwd.px)
        {
            (void)c;
            if (fwd.count() == 1)
                continue;
            bool linked = false;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if ((dx || dy) && fwd.has(p.first + dx, p.second + dy))
                        linked = true;
            REQUIRE(linked);
        }
    }
}

TEST_CASE("stampLine with a one pixel stamp is exactly the Bresenham line", "[raster][lines]")
{
    RtSink a, b;
    raster::stampLine(a, raster::Stamp::square(1), 3, 4, 40, 17, kRtBig);
    raster::bresenham(3, 4, 40, 17, [&](int x, int y) { b.plot(x, y, 255); });
    REQUIRE(a.px == b.px);
}

TEST_CASE("stampLine makes a thick line as wide as the stamp", "[raster][lines]")
{
    RtSink s;
    raster::stampLine(s, raster::Stamp::square(5), 10, 10, 30, 10, kRtBig);
    REQUIRE(s.count() == 25 * 5); // 20 + 5 columns, 5 rows
    REQUIRE(s.has(8, 8));
    REQUIRE(s.has(32, 12));
    REQUIRE_FALSE(s.has(8, 13));
    REQUIRE_FALSE(s.has(33, 10));
}

TEST_CASE("stampLine round ends are round, and the line is symmetric about its middle", "[raster][lines]")
{
    RtSink s;
    raster::stampLine(s, raster::Stamp::round(7), 20, 20, 40, 20, kRtBig);
    for (const auto& [p, c] : s.px)
    {
        (void)c;
        REQUIRE(s.has(60 - p.first, p.second)); // mirrored about x = 30
        REQUIRE(s.has(p.first, 40 - p.second)); // mirrored about y = 20
    }
    REQUIRE_FALSE(s.has(17, 17)); // a corner of the square the cap does not fill
    REQUIRE(s.has(17, 20));
}

TEST_CASE("stampLine skips steps whose stamp cannot reach the clip box", "[raster][lines]")
{
    RtSink s;
    raster::stampLine(s, raster::Stamp::square(5), -500, 50, -300, 50, IRect{0, 0, 100, 100});
    REQUIRE(s.calls == 0); // the whole line is outside
    RtSink t;
    raster::stampLine(t, raster::Stamp::square(1), -100000, 5, 100000, 5, IRect{0, 0, 10, 10});
    REQUIRE(t.count() == 10); // only the pixels that can show were asked for
    RtSink u; // a line that starts outside and enters
    raster::stampLine(u, raster::Stamp::square(5), -50, 5, 5, 5, IRect{0, 0, 10, 10});
    REQUIRE(u.has(0, 5));
    REQUIRE(u.has(7, 7));
}

TEST_CASE("toFixed rounds to 1/16 pixel and clamps absurd values", "[raster][lines]")
{
    REQUIRE(raster::toFixed(0, 0).x == 0);
    REQUIRE(raster::toFixed(1.0f, 2.5f).x == 16);
    REQUIRE(raster::toFixed(1.0f, 2.5f).y == 40);
    REQUIRE(raster::toFixed(0.03f, 0).x == 0);    // 0.48 sixteenths
    REQUIRE(raster::toFixed(0.04f, 0).x == 1);    // 0.64
    REQUIRE(raster::toFixed(-0.04f, 0).x == -1);
    REQUIRE(raster::toFixed(1e30f, -1e30f).x == 1048576 * 16);
    REQUIRE(raster::toFixed(1e30f, -1e30f).y == -1048576 * 16);
    REQUIRE(raster::capsuleRadius(1.0f) == 8);
    REQUIRE(raster::capsuleRadius(4.0f) == 32);
    REQUIRE(raster::capsuleRadius(-3.0f) == 0);
    REQUIRE(raster::floorDiv(-1, 16) == -1);
    REQUIRE(raster::floorDiv(-16, 16) == -1);
    REQUIRE(raster::floorDiv(-17, 16) == -2);
    REQUIRE(raster::floorDiv(31, 16) == 1);
}

TEST_CASE("capsule: a one pixel wide line through pixel centers is a one pixel line", "[raster][lines]")
{
    RtSink s;
    const raster::Fixed a{16 * 10 + 8, 16 * 10 + 8}, b{16 * 20 + 8, 16 * 10 + 8};
    raster::capsule(s, a, b, raster::capsuleRadius(1.0f), kRtBig);
    REQUIRE(s.count() == 11);
    for (int x = 10; x <= 20; ++x)
        REQUIRE(s.cov(x, 10) == 255);
}

TEST_CASE("capsule: a three pixel line has a solid core and a soft edge", "[raster][lines]")
{
    RtSink s;
    const raster::Fixed a{16 * 10 + 8, 16 * 10 + 8}, b{16 * 20 + 8, 16 * 10 + 8};
    raster::capsule(s, a, b, raster::capsuleRadius(3.0f), kRtBig);
    for (int x = 10; x <= 20; ++x)
        for (int y : {9, 10, 11})
            REQUIRE(s.cov(x, y) == 255);
    REQUIRE_FALSE(s.has(15, 8));
    REQUIRE_FALSE(s.has(15, 12));
    REQUIRE(s.cov(9, 10) == 255);  // the round cap
    REQUIRE_FALSE(s.has(8, 10));
    const int corner = s.cov(9, 9);   // the cap's rounded corner is partly covered
    REQUIRE(corner > 0);
    REQUIRE(corner < 255);
}

TEST_CASE("capsule: a line between pixel boundaries has a half covered edge", "[raster][lines]")
{
    RtSink s;
    // Two pixels wide, centered on y = 10.0 (the boundary between rows 9 and 10).
    const raster::Fixed a{16 * 10, 16 * 10}, b{16 * 30, 16 * 10};
    raster::capsule(s, a, b, raster::capsuleRadius(2.0f), kRtBig);
    REQUIRE(s.cov(20, 9) == 255);
    REQUIRE(s.cov(20, 10) == 255);
    REQUIRE_FALSE(s.has(20, 8));
    // A width of 1: rows 9 and 10 are each half covered.
    RtSink t;
    raster::capsule(t, a, b, raster::capsuleRadius(1.0f), kRtBig);
    REQUIRE(t.cov(20, 9) == t.cov(20, 10));
    REQUIRE(std::abs(t.cov(20, 9) - 128) <= 1);
}

TEST_CASE("capsule: a point is a disc, mirror symmetric about its center", "[raster][lines]")
{
    RtSink s;
    const raster::Fixed c{16 * 50 + 8, 16 * 50 + 8};
    raster::capsule(s, c, c, raster::capsuleRadius(21.0f), kRtBig);
    REQUIRE(s.cov(50, 50) == 255);
    for (int dy = -14; dy <= 14; ++dy)
        for (int dx = -14; dx <= 14; ++dx)
        {
            REQUIRE(s.cov(50 + dx, 50 + dy) == s.cov(50 - dx, 50 + dy));
            REQUIRE(s.cov(50 + dx, 50 + dy) == s.cov(50 + dy, 50 + dx));
        }
    REQUIRE(s.cov(50 + 10, 50) == 255);
    REQUIRE(s.cov(50 + 11, 50) < 255);
    REQUIRE_FALSE(s.has(50 + 12, 50));
}

TEST_CASE("capsule gives the same coverage whichever end it starts from", "[raster][lines]")
{
    std::mt19937 rng(5);
    auto pick = [&] { return std::uniform_int_distribution<int>(16 * 5, 16 * 60)(rng); };
    for (int n = 0; n < 200; ++n)
    {
        const raster::Fixed a{pick(), pick()}, b{pick(), pick()};
        const int r = std::uniform_int_distribution<int>(4, 90)(rng);
        RtSink fwd, back;
        raster::capsule(fwd, a, b, r, kRtBig);
        raster::capsule(back, b, a, r, kRtBig);
        REQUIRE(fwd.px == back.px);
    }
}

TEST_CASE("capsule coverage stays in 1..255 and a wider line never covers less", "[raster][lines]")
{
    const raster::Fixed a{16 * 12 + 3, 16 * 9 + 11}, b{16 * 40 + 5, 16 * 33 + 1};
    RtSink thin, wide;
    raster::capsule(thin, a, b, raster::capsuleRadius(3.0f), kRtBig);
    raster::capsule(wide, a, b, raster::capsuleRadius(6.0f), kRtBig);
    for (const auto& [p, c] : thin.px)
    {
        REQUIRE(c >= 1);
        REQUIRE(c <= 255);
        REQUIRE(wide.cov(p.first, p.second) >= c);
    }
    REQUIRE(wide.count() > thin.count());
}

TEST_CASE("capsule reports only pixels inside the clip box", "[raster][lines]")
{
    RtSink s;
    const IRect clip{10, 10, 20, 20};
    raster::capsule(s, raster::Fixed{0, 0}, raster::Fixed{16 * 40, 16 * 40}, raster::capsuleRadius(8.0f), clip);
    REQUIRE(s.count() > 0);
    for (const auto& [p, c] : s.px)
    {
        (void)c;
        REQUIRE(clip.contains(p.first, p.second));
    }
    RtSink none;
    raster::capsule(none, raster::Fixed{0, 0}, raster::Fixed{16, 16}, 40, IRect{100, 100, 110, 110});
    REQUIRE(none.calls == 0);
}

TEST_CASE("capsule survives far away and zero sized lines without overflow", "[raster][lines]")
{
    RtSink s;
    const raster::Fixed far = raster::toFixed(1e9f, -1e9f);
    raster::capsule(s, far, far, raster::capsuleRadius(50.0f), IRect{0, 0, 100, 100});
    REQUIRE(s.calls == 0);
    raster::capsule(s, raster::Fixed{0, 0}, far, 0, IRect{0, 0, 100, 100}); // radius 0
    REQUIRE(s.count() >= 0);
}

// ---- shapes ----

TEST_CASE("fillRect plots every pixel of the box inside the clip", "[raster][shape]")
{
    RtSink s;
    raster::fillRect(s, IRect{2, 3, 7, 6}, kRtBig);
    REQUIRE(s.count() == 15);
    REQUIRE(s.cov(2, 3) == 255);
    REQUIRE(s.cov(6, 5) == 255);
    RtSink c;
    raster::fillRect(c, IRect{-5, -5, 5, 5}, IRect{0, 0, 100, 100});
    REQUIRE(c.count() == 25);
}

TEST_CASE("outlineRect with a one pixel stamp is the border of the box", "[raster][shape]")
{
    RtSink s;
    raster::outlineRect(s, raster::Stamp::square(1), IRect{10, 20, 25, 30}, kRtBig);
    REQUIRE(s.count() == 2 * 15 + 2 * 10 - 4);
    for (int x = 10; x < 25; ++x)
    {
        REQUIRE(s.has(x, 20));
        REQUIRE(s.has(x, 29));
    }
    for (int y = 20; y < 30; ++y)
    {
        REQUIRE(s.has(10, y));
        REQUIRE(s.has(24, y));
    }
    REQUIRE_FALSE(s.has(15, 25)); // the inside is empty
    RtSink e;
    raster::outlineRect(e, raster::Stamp::square(1), IRect{}, kRtBig);
    REQUIRE(e.calls == 0);
}

TEST_CASE("outlineRect with a square stamp has square corners and the stamp's thickness", "[raster][shape]")
{
    RtSink s;
    raster::outlineRect(s, raster::Stamp::square(3), IRect{10, 10, 30, 30}, kRtBig);
    REQUIRE(s.has(9, 9)); // outer corner, square
    REQUIRE(s.has(30, 30));
    REQUIRE(s.has(11, 11)); // inner edge
    REQUIRE_FALSE(s.has(13, 13));
    REQUIRE_FALSE(s.has(8, 20));
}

TEST_CASE("fillEllipse gives exact small ellipses", "[raster][shape]")
{
    auto count = [](int w, int h)
    {
        RtSink s;
        raster::fillEllipse(s, IRect{0, 0, w, h}, kRtBig);
        return s.count();
    };
    REQUIRE(count(1, 1) == 1);
    REQUIRE(count(2, 2) == 4);
    REQUIRE(count(3, 3) == 9);
    REQUIRE(count(4, 4) == 12);
    REQUIRE(count(5, 5) == 21);
    REQUIRE(count(9, 1) == 9); // a flat ellipse is a line
    REQUIRE(count(1, 9) == 9);
}

TEST_CASE("fillEllipse is symmetric, stays in its box and has about the right area", "[raster][shape]")
{
    for (const auto& [w, h] : {std::pair{40, 40}, std::pair{41, 40}, std::pair{39, 12}, std::pair{12, 39},
                               std::pair{200, 87}, std::pair{7, 90}})
    {
        const IRect box{5, 9, 5 + w, 9 + h};
        RtSink s;
        raster::fillEllipse(s, box, kRtBig);
        int minX = 1 << 30, maxX = -(1 << 30), minY = 1 << 30, maxY = -(1 << 30);
        for (const auto& [p, c] : s.px)
        {
            (void)c;
            REQUIRE(box.contains(p.first, p.second));
            REQUIRE(s.has(box.x0 + box.x1 - 1 - p.first, p.second)); // mirror in x
            REQUIRE(s.has(p.first, box.y0 + box.y1 - 1 - p.second)); // mirror in y
            minX = std::min(minX, p.first);
            maxX = std::max(maxX, p.first);
            minY = std::min(minY, p.second);
            maxY = std::max(maxY, p.second);
        }
        REQUIRE(minX == box.x0);
        REQUIRE(maxX == box.x1 - 1);
        REQUIRE(minY == box.y0);
        REQUIRE(maxY == box.y1 - 1);
        const double area = 3.14159265 / 4.0 * w * h;
        REQUIRE(std::fabs(s.count() - area) <= 0.04 * area + 4);
    }
}

TEST_CASE("fillEllipse follows the equation: a pixel is in exactly when its center is", "[raster][shape]")
{
    const int w = 31, h = 18;
    RtSink s;
    raster::fillEllipse(s, IRect{0, 0, w, h}, kRtBig);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const long long dx = 2LL * x + 1 - w, dy = 2LL * y + 1 - h;
            const bool in = dx * dx * h * h + dy * dy * w * w <= static_cast<long long>(w) * w * h * h;
            REQUIRE(s.has(x, y) == in);
        }
}

TEST_CASE("fillEllipse and the clip: only visible rows are asked for, and huge boxes are safe", "[raster][shape]")
{
    RtSink s;
    raster::fillEllipse(s, IRect{-100000, -100000, 100000, 100000}, IRect{0, 0, 50, 50}); // limited to +-16384
    REQUIRE(s.count() == 50 * 50); // the page is deep inside this ellipse
    RtSink empty;
    raster::fillEllipse(empty, IRect{}, kRtBig);
    REQUIRE(empty.calls == 0);
    RtSink clipped;
    raster::fillEllipse(clipped, IRect{0, 0, 40, 40}, IRect{0, 0, 20, 20});
    for (const auto& [p, c] : clipped.px)
    {
        (void)c;
        REQUIRE(p.first < 20);
        REQUIRE(p.second < 20);
    }
}

TEST_CASE("outlineEllipse is the thin closed ring of the filled ellipse", "[raster][shape]")
{
    for (const auto& [w, h] : {std::pair{20, 20}, std::pair{33, 14}, std::pair{14, 33}, std::pair{5, 5},
                               std::pair{3, 3}, std::pair{100, 60}})
    {
        const IRect box{4, 6, 4 + w, 6 + h};
        RtSink fill, ring;
        raster::fillEllipse(fill, box, kRtBig);
        raster::outlineEllipse(ring, raster::Stamp::square(1), box, kRtBig);
        for (const auto& [p, c] : fill.px)
        {
            (void)c;
            const bool edge = !fill.has(p.first - 1, p.second) || !fill.has(p.first + 1, p.second) ||
                              !fill.has(p.first, p.second - 1) || !fill.has(p.first, p.second + 1);
            REQUIRE(ring.has(p.first, p.second) == edge); // exactly the pixels that touch the outside
        }
        for (const auto& [p, c] : ring.px)
        {
            (void)c;
            REQUIRE(fill.has(p.first, p.second));
            REQUIRE(ring.has(box.x0 + box.x1 - 1 - p.first, p.second));
            REQUIRE(ring.has(p.first, box.y0 + box.y1 - 1 - p.second));
        }
        // One closed loop: every ring pixel is reachable from any other through 8-way neighbors.
        std::set<std::pair<int, int>> seen;
        std::vector<std::pair<int, int>> todo{ring.px.begin()->first};
        while (!todo.empty())
        {
            const auto p = todo.back();
            todo.pop_back();
            if (!seen.insert(p).second)
                continue;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (ring.has(p.first + dx, p.second + dy))
                        todo.emplace_back(p.first + dx, p.second + dy);
        }
        REQUIRE(static_cast<int>(seen.size()) == ring.count());
    }
}

TEST_CASE("outlineEllipse with a bigger stamp is a thick ring around the same line", "[raster][shape]")
{
    const IRect box{20, 20, 80, 60};
    RtSink thin, thick;
    raster::outlineEllipse(thin, raster::Stamp::square(1), box, kRtBig);
    raster::outlineEllipse(thick, raster::Stamp::round(7), box, kRtBig);
    for (const auto& [p, c] : thin.px)
    {
        (void)c;
        REQUIRE(thick.has(p.first, p.second));
    }
    REQUIRE(thick.count() > 4 * thin.count());
    REQUIRE(thick.has(20 - 3, 40)); // sticks out 3 on the left
    REQUIRE_FALSE(thick.has(20 - 4, 40));
    RtSink e;
    raster::outlineEllipse(e, raster::Stamp::round(7), IRect{}, kRtBig);
    REQUIRE(e.calls == 0);
}

TEST_CASE("outlineEllipse only reports rows that can reach the clip", "[raster][shape]")
{
    RtSink s;
    raster::outlineEllipse(s, raster::Stamp::square(1), IRect{0, 0, 400, 400}, IRect{0, 0, 400, 10});
    for (const auto& [p, c] : s.px)
    {
        (void)c;
        REQUIRE(p.second <= 10);
    }
    REQUIRE(s.count() > 0);
}

TEST_CASE("limited moves a box into the range the ellipse arithmetic can hold", "[raster][shape]")
{
    REQUIRE(raster::limited(IRect{-100000, 5, 100000, 9}) == IRect{-16384, 5, 16384, 9});
    REQUIRE(raster::limited(IRect{1, 2, 3, 4}) == IRect{1, 2, 3, 4});
}

// ---- helpers the tools use ----

TEST_CASE("pixelOf is the pixel a document position is in, and is safe for any float", "[raster][lines]")
{
    REQUIRE(raster::pixelOf(0.0f) == 0);
    REQUIRE(raster::pixelOf(0.99f) == 0);
    REQUIRE(raster::pixelOf(1.0f) == 1);
    REQUIRE(raster::pixelOf(-0.01f) == -1);
    REQUIRE(raster::pixelOf(-1.0f) == -1);
    REQUIRE(raster::pixelOf(1e30f) == 1048576);
    REQUIRE(raster::pixelOf(-1e30f) == -1048576);
    REQUIRE(raster::pixelOf(std::numeric_limits<float>::quiet_NaN()) == 0);
    REQUIRE(raster::toFixed(std::numeric_limits<float>::quiet_NaN(), 1.0f).x == 0);
    REQUIRE(raster::capsuleRadius(std::numeric_limits<float>::quiet_NaN()) == 0);
}

TEST_CASE("flattenQuad ends exactly on the end point and stays on the curve", "[raster][lines]")
{
    const raster::Fixed p0{0, 0}, c{16 * 50, 16 * 100}, p2{16 * 100, 0};
    std::vector<raster::Fixed> pts;
    raster::flattenQuad(p0, c, p2, [&](raster::Fixed f) { pts.push_back(f); });
    REQUIRE(pts.size() >= 2);
    REQUIRE(pts.size() <= 32);
    REQUIRE(pts.back().x == p2.x);
    REQUIRE(pts.back().y == p2.y);
    // The curve is x = 100 t, y = 200 t (1 - t) here (in pixels): y = 2 x (1 - x / 100).
    for (const raster::Fixed& f : pts)
    {
        const double x = f.x / 16.0, y = f.y / 16.0;
        REQUIRE(std::fabs(y - 2.0 * x * (1.0 - x / 100.0)) < 0.2);
    }
    // Moves left to right, never back.
    for (std::size_t i = 1; i < pts.size(); ++i)
        REQUIRE(pts[i].x >= pts[i - 1].x);
}

TEST_CASE("flattenQuad uses more pieces for a longer curve and at least two for a tiny one", "[raster][lines]")
{
    auto pieces = [](int len)
    {
        int n = 0;
        raster::flattenQuad(raster::Fixed{0, 0}, raster::Fixed{16 * len / 2, 0}, raster::Fixed{16 * len, 0},
                            [&](raster::Fixed) { ++n; });
        return n;
    };
    REQUIRE(pieces(1) == 2);
    REQUIRE(pieces(40) > pieces(8));
    REQUIRE(pieces(100000) == 32);
}

TEST_CASE("flattenQuad rounds negative positions the same way as positive ones", "[raster][lines]")
{
    std::vector<raster::Fixed> a, b;
    raster::flattenQuad(raster::Fixed{0, 0}, raster::Fixed{16 * 7 + 3, 16 * 9 + 5}, raster::Fixed{16 * 20 + 1, 16 * 3}, [&](raster::Fixed f) { a.push_back(f); });
    raster::flattenQuad(raster::Fixed{0, 0}, raster::Fixed{-(16 * 7 + 3), -(16 * 9 + 5)}, raster::Fixed{-(16 * 20 + 1), -(16 * 3)}, [&](raster::Fixed f) { b.push_back(f); });
    REQUIRE(a.size() == b.size());
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        // Mirrored: equal up to the rounding of an exact half (which goes up in both).
        REQUIRE(std::abs(a[i].x + b[i].x) <= 1);
        REQUIRE(std::abs(a[i].y + b[i].y) <= 1);
    }
}

TEST_CASE("CapsulePath draws the steps of a smoothed path as capsules, continuing across calls", "[raster][lines]")
{
    RtSink whole, parts;
    {
        raster::CapsulePath<RtSink> path(whole, 5.0f, kRtBig);
        path.moveTo(Point{10.5f, 10.5f});
        path.lineTo(Point{40.5f, 10.5f});
        path.quadTo(Point{60.5f, 10.5f}, Point{60.5f, 40.5f});
    }
    {
        raster::CapsulePath<RtSink> a(parts, 5.0f, kRtBig);
        a.moveTo(Point{10.5f, 10.5f});
        a.lineTo(Point{40.5f, 10.5f});
        raster::CapsulePath<RtSink> b(parts, 5.0f, kRtBig, a.cur()); // a new call picks up where it left off
        b.quadTo(Point{60.5f, 10.5f}, Point{60.5f, 40.5f});
    }
    REQUIRE(whole.px == parts.px);
    REQUIRE(whole.cov(25, 10) == 255);
    REQUIRE(whole.cov(60, 40) == 255);
    REQUIRE(whole.has(60, 25));
}

TEST_CASE("CapsulePath dot is a disc of the line width, and a path with a gap-free join", "[raster][lines]")
{
    RtSink s;
    raster::CapsulePath<RtSink> path(s, 9.0f, kRtBig);
    path.dot(Point{50.5f, 50.5f});
    REQUIRE(s.cov(50, 50) == 255);
    REQUIRE(s.cov(54, 50) == 255);
    REQUIRE(s.cov(55, 50) == 0);
    REQUIRE(s.cov(50, 46) == 255);

    // Two segments meeting at a sharp angle leave no hole at the join.
    RtSink j;
    raster::CapsulePath<RtSink> p2(j, 7.0f, kRtBig);
    p2.moveTo(Point{20.5f, 20.5f});
    p2.lineTo(Point{60.5f, 22.5f});
    p2.lineTo(Point{20.5f, 24.5f});
    for (int y = 21; y <= 24; ++y)
        REQUIRE(j.cov(60, y) == 255);
}

// ---- Stamper: pressing a stamp along a path without replotting ----

TEST_CASE("Stamp round and square are solid, with the runs of their rows", "[raster][stamp]")
{
    for (int s = 1; s <= 40; ++s)
        for (const raster::Stamp& st : {raster::Stamp::round(s), raster::Stamp::square(s)})
        {
            REQUIRE(st.solid());
            for (int j = 0; j < s; ++j)
            {
                REQUIRE(st.rowFirst(j) <= st.rowLast(j)); // no empty rows in a disc
                for (int i = 0; i < s; ++i)
                    REQUIRE((st.at(i, j) != 0) == (i >= st.rowFirst(j) && i <= st.rowLast(j)));
            }
        }
    REQUIRE(raster::Stamp::round(5).rowFirst(0) == 1); // the corners are off
    REQUIRE(raster::Stamp::round(5).rowLast(0) == 3);
}

TEST_CASE("Stamper plots the same pixels as pressing the stamp at every point", "[raster][stamp]")
{
    std::mt19937 rng(31);
    for (int n = 0; n < 300; ++n)
    {
        const int size = std::uniform_int_distribution<int>(1, 25)(rng);
        const raster::Stamp st = (n % 2) ? raster::Stamp::round(size) : raster::Stamp::square(size);
        const IRect clip{0, 0, 90, 70};
        RtSink naive, fast;
        raster::Stamper<RtSink> stamper(fast, st, clip);
        int x = std::uniform_int_distribution<int>(-10, 100)(rng), y = std::uniform_int_distribution<int>(-10, 80)(rng);
        for (int step = 0; step < 40; ++step)
        {
            // Mostly small steps (a line), sometimes a jump (the next run of a shape).
            const int reach = rng() % 6 == 0 ? 60 : 3;
            x += std::uniform_int_distribution<int>(-reach, reach)(rng);
            y += std::uniform_int_distribution<int>(-reach, reach)(rng);
            if (!raster::stampOutside(st, x, y, clip))
                raster::place(naive, st, x, y);
            stamper.press(x, y);
        }
        REQUIRE(fast.px == naive.px);
    }
}

TEST_CASE("Stamper reports far fewer pixels than pressing the whole stamp each time", "[raster][stamp]")
{
    const raster::Stamp st = raster::Stamp::round(60);
    RtSink naive, fast;
    raster::Stamper<RtSink> stamper(fast, st, kRtBig);
    for (int x = 100; x < 400; ++x)
    {
        raster::place(naive, st, x, 200);
        stamper.press(x, 200);
    }
    REQUIRE(fast.px == naive.px);
    REQUIRE(fast.calls * 20 < naive.calls);
}

TEST_CASE("Stamper skips presses that cannot reach the clip and keeps its place", "[raster][stamp]")
{
    const raster::Stamp st = raster::Stamp::square(5);
    RtSink s;
    raster::Stamper<RtSink> stamper(s, st, IRect{0, 0, 20, 20});
    stamper.press(10, 10);
    const int before = s.calls;
    stamper.press(500, 500); // outside: nothing, and the last press is still (10, 10)
    REQUIRE(s.calls == before);
    stamper.press(11, 10);
    REQUIRE(s.calls == before + 5); // just the new column
}

TEST_CASE("Bitmap uniform says whether a rectangle is one color", "[raster]")
{
    Bitmap b(8, 8, Rgba8{4, 4, 4, 255});
    REQUIRE(b.uniform() == Rgba8{4, 4, 4, 255});
    b.at(5, 6) = Rgba8{4, 4, 5, 255};
    REQUIRE_FALSE(b.uniform().has_value());
    REQUIRE(b.uniform(IRect{0, 0, 8, 6}) == Rgba8{4, 4, 4, 255}); // not including the odd one
    REQUIRE_FALSE(b.uniform(IRect{5, 6, 6, 7}).value_or(Rgba8{}) == Rgba8{4, 4, 4, 255});
    REQUIRE(b.uniform(IRect{5, 6, 6, 7}) == Rgba8{4, 4, 5, 255}); // a one-pixel box is that pixel
    REQUIRE(b.uniform(IRect{-5, -5, 3, 3}) == Rgba8{4, 4, 4, 255}); // clipped
    REQUIRE_FALSE(b.uniform(IRect{20, 20, 30, 30}).has_value());     // nothing inside the bitmap
    REQUIRE_FALSE(Bitmap{}.uniform().has_value());
}
