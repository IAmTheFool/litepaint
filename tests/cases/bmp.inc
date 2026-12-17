// The BMP reader and writer (core/image/bmp_*.hpp) and the codec that routes to them
// (core/image/builtin_formats_codec.hpp). No liteui: the files here are made by hand.

namespace
{
using Bytes = std::vector<std::uint8_t>;

// A picture of w x h with pixels from a fixed pseudo-random sequence, all opaque.
RasterImage bmpNoise(int w, int h, unsigned seed = 1)
{
    RasterImage img;
    img.width = w;
    img.height = h;
    std::mt19937 rng(seed);
    for (int i = 0; i < w * h; ++i)
    {
        img.rgba.push_back(static_cast<std::uint8_t>(rng() & 0xFF));
        img.rgba.push_back(static_cast<std::uint8_t>(rng() & 0xFF));
        img.rgba.push_back(static_cast<std::uint8_t>(rng() & 0xFF));
        img.rgba.push_back(255);
    }
    return img;
}

// A picture whose pixel (x, y) is `at(x, y)` (r, g, b), opaque.
template <typename F>
RasterImage bmpMade(int w, int h, F at)
{
    RasterImage img;
    img.width = w;
    img.height = h;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const bmp::Rgb c = at(x, y);
            img.rgba.push_back(c.r);
            img.rgba.push_back(c.g);
            img.rgba.push_back(c.b);
            img.rgba.push_back(255);
        }
    return img;
}

bool samePixels(const RasterImage& a, const RasterImage& b)
{
    return a.width == b.width && a.height == b.height && a.rgba == b.rgba;
}

Bytes bmpEncoded(const RasterImage& img, bmp::Depth depth)
{
    Bytes out;
    std::string error;
    REQUIRE(bmp::encode(img, depth, out, error));
    REQUIRE(error.empty());
    return out;
}

std::optional<RasterImage> bmpDecoded(const Bytes& bytes, std::string& error)
{
    return bmp::decode(bytes, error);
}

// A BMP made by hand: the 14-byte file header, a DIB header of `dibSize` bytes (the 40 bytes
// that matter are filled in; a bigger header is padded with zeros), `between` (a palette or
// bit-field masks), then `pixels`. `h` negative means rows run top to bottom.
Bytes bmpHand(int w, int h, int bpp, unsigned compression, unsigned clrUsed, const Bytes& between,
              const Bytes& pixels, unsigned dibSize = 40)
{
    Bytes b{'B', 'M'};
    bmp::put32(b, static_cast<std::uint32_t>(14 + dibSize + between.size() + pixels.size()));
    bmp::put32(b, 0);
    bmp::put32(b, static_cast<std::uint32_t>(14 + dibSize + between.size()));
    bmp::put32(b, dibSize);
    bmp::put32(b, static_cast<std::uint32_t>(w));
    bmp::put32(b, static_cast<std::uint32_t>(h));
    bmp::put16(b, 1);
    bmp::put16(b, static_cast<std::uint32_t>(bpp));
    bmp::put32(b, compression);
    bmp::put32(b, 0);
    bmp::put32(b, 2835);
    bmp::put32(b, 2835);
    bmp::put32(b, clrUsed);
    bmp::put32(b, 0);
    b.resize(14 + dibSize, 0); // the rest of a bigger header
    b.insert(b.end(), between.begin(), between.end());
    b.insert(b.end(), pixels.begin(), pixels.end());
    return b;
}

Bytes bmpMasks(std::initializer_list<std::uint32_t> masks)
{
    Bytes m;
    for (std::uint32_t v : masks)
        bmp::put32(m, v);
    return m;
}

void setLe32(Bytes& b, std::size_t at, std::uint32_t v)
{
    for (std::size_t i = 0; i < 4; ++i)
        b[at + i] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF);
}
void setLe16(Bytes& b, std::size_t at, std::uint32_t v)
{
    b[at] = static_cast<std::uint8_t>(v & 0xFF);
    b[at + 1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
}

std::string bmpError(const Bytes& b)
{
    std::string error;
    const std::optional<RasterImage> got = bmp::decode(b, error);
    REQUIRE_FALSE(got.has_value());
    REQUIRE_FALSE(error.empty());
    return error;
}

bool bmpContains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
} // namespace

// ---- Writing ------------------------------------------------------------------------------

TEST_CASE("BMP 24-bit: the bytes of a 2 x 2 picture, bottom row first, rows padded to 4", "[bmp]")
{
    const RasterImage img = bmpMade(2, 2,
                                    [](int x, int y)
                                    {
                                        if (x == 0 && y == 0) return bmp::Rgb{255, 0, 0};
                                        if (x == 1 && y == 0) return bmp::Rgb{0, 255, 0};
                                        if (x == 0 && y == 1) return bmp::Rgb{0, 0, 255};
                                        return bmp::Rgb{255, 255, 255};
                                    });
    const Bytes b = bmpEncoded(img, bmp::Depth::True24);
    REQUIRE(b.size() == 54 + 16); // two rows of 6 bytes + 2 padding
    REQUIRE(b[0] == 'B');
    REQUIRE(b[1] == 'M');
    REQUIRE(bmp::le32(b, 2) == b.size());
    REQUIRE(bmp::le32(b, 10) == 54); // no palette
    REQUIRE(bmp::le32(b, 14) == 40);
    REQUIRE(bmp::le32(b, 18) == 2);
    REQUIRE(bmp::le32(b, 22) == 2); // positive: bottom up
    REQUIRE(bmp::le16(b, 26) == 1);
    REQUIRE(bmp::le16(b, 28) == 24);
    REQUIRE(bmp::le32(b, 30) == 0);
    REQUIRE(bmp::le32(b, 34) == 16);
    const Bytes rows(b.begin() + 54, b.end());
    // The bottom row (blue, white) comes first, in B G R order; then the top (red, green).
    REQUIRE(rows == Bytes{255, 0, 0, 255, 255, 255, 0, 0, //
                          0, 0, 255, 0, 255, 0, 0, 0});
}

TEST_CASE("BMP header fields for each depth: palette size, offset and file size", "[bmp]")
{
    const RasterImage img = bmpNoise(5, 3);
    struct Case { bmp::Depth depth; unsigned bpp; unsigned palette; };
    for (const Case c : {Case{bmp::Depth::Mono1, 1, 2}, Case{bmp::Depth::Color4, 4, 16}, Case{bmp::Depth::Color8, 8, 256},
                         Case{bmp::Depth::True24, 24, 0}})
    {
        const Bytes b = bmpEncoded(img, c.depth);
        INFO("bpp " << c.bpp);
        REQUIRE(bmp::le32(b, 2) == b.size());
        REQUIRE(bmp::le32(b, 10) == 54 + c.palette * 4);
        REQUIRE(bmp::le16(b, 28) == c.bpp);
        REQUIRE(bmp::le32(b, 46) == c.palette); // colors used
        const std::uint32_t stride = static_cast<std::uint32_t>(bmp::rowStride(5, static_cast<int>(c.bpp)));
        REQUIRE(bmp::le32(b, 34) == stride * 3);
        REQUIRE(b.size() == 54 + c.palette * 4 + stride * 3);
    }
}

TEST_CASE("BMP 24-bit round trip is exact, at widths that need every amount of padding", "[bmp]")
{
    for (int w = 1; w <= 9; ++w)
        for (int h : {1, 2, 5})
        {
            const RasterImage img = bmpNoise(w, h, static_cast<unsigned>(w * 10 + h));
            std::string error;
            const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::True24), error);
            INFO(w << " x " << h << ": " << error);
            REQUIRE(got.has_value());
            REQUIRE(samePixels(must(got), img));
        }
}

TEST_CASE("BMP 24-bit round trip of a larger picture", "[bmp]")
{
    const RasterImage img = bmpNoise(301, 207, 7);
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::True24), error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));
}

TEST_CASE("BMP 256 colors: a picture made of palette colors round-trips exactly", "[bmp]")
{
    const RasterImage img = bmpMade(16, 16, [](int x, int y) { return bmp::rgb332Entry(y * 16 + x); });
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::Color8), error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));
}

TEST_CASE("BMP 256 colors: any picture comes back as its nearest 3-3-2 colors, white and black exact", "[bmp]")
{
    const RasterImage img = bmpNoise(13, 9, 3);
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::Color8), error);
    REQUIRE(got.has_value());
    for (std::size_t i = 0; i < img.rgba.size(); i += 4)
    {
        const bmp::Rgb want = bmp::rgb332Entry(bmp::rgb332Index(img.rgba[i], img.rgba[i + 1], img.rgba[i + 2]));
        REQUIRE(must(got).rgba[i] == want.r);
        REQUIRE(must(got).rgba[i + 1] == want.g);
        REQUIRE(must(got).rgba[i + 2] == want.b);
        // The rounding keeps every channel within half a level of the original.
        REQUIRE(std::abs(int{must(got).rgba[i]} - int{img.rgba[i]}) <= 19);
        REQUIRE(std::abs(int{must(got).rgba[i + 2]} - int{img.rgba[i + 2]}) <= 43);
    }
    REQUIRE(bmp::rgb332Entry(bmp::rgb332Index(255, 255, 255)).r == 255);
    REQUIRE(bmp::rgb332Entry(bmp::rgb332Index(255, 255, 255)).b == 255);
    REQUIRE(bmp::rgb332Entry(bmp::rgb332Index(0, 0, 0)).g == 0);
}

TEST_CASE("BMP 16 colors: the Windows colors round-trip, other colors go to the nearest", "[bmp]")
{
    const RasterImage img = bmpMade(5, 4, [](int x, int y) { return bmp::kWindows16[static_cast<std::size_t>((y * 5 + x) % 16)]; });
    std::string error;
    std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::Color4), error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));

    const RasterImage near = bmpMade(2, 1, [](int x, int) { return x == 0 ? bmp::Rgb{250, 10, 12} : bmp::Rgb{140, 120, 130}; });
    got = bmpDecoded(bmpEncoded(near, bmp::Depth::Color4), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 255); // red
    REQUIRE(must(got).rgba[1] == 0);
    REQUIRE(must(got).rgba[2] == 0);
    REQUIRE(must(got).rgba[4] == 128); // gray
    REQUIRE(must(got).rgba[5] == 128);
    REQUIRE(must(got).rgba[6] == 128);
    REQUIRE(bmp::nearestWindows16(0, 0, 0) == 0);
    REQUIRE(bmp::nearestWindows16(255, 255, 255) == 15);
}

TEST_CASE("BMP monochrome: black and white round-trip; the cut is at a luminance of 128", "[bmp]")
{
    for (int w : {1, 7, 8, 9, 31, 32, 33})
    {
        const RasterImage img = bmpMade(w, 3, [](int x, int y) { return (x + y) % 2 == 0 ? bmp::Rgb{0, 0, 0} : bmp::Rgb{255, 255, 255}; });
        std::string error;
        const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::Mono1), error);
        INFO("width " << w << ": " << error);
        REQUIRE(got.has_value());
        REQUIRE(samePixels(must(got), img));
    }
    const RasterImage grays = bmpMade(3, 1, [](int x, int) { return x == 0 ? bmp::Rgb{127, 127, 127} : x == 1 ? bmp::Rgb{128, 128, 128} : bmp::Rgb{255, 0, 0}; });
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(grays, bmp::Depth::Mono1), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 0);   // 127: black
    REQUIRE(must(got).rgba[4] == 255); // 128: white
    REQUIRE(must(got).rgba[8] == 0);   // pure red is dark (luminance 76)
}

TEST_CASE("BMP writing lays transparent pixels over white and ignores nothing else", "[bmp]")
{
    RasterImage img;
    img.width = 3;
    img.height = 1;
    img.rgba = {0, 0, 0, 0, /**/ 0, 0, 0, 128, /**/ 10, 20, 30, 255};
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpEncoded(img, bmp::Depth::True24), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 255); // fully transparent: white
    REQUIRE(must(got).rgba[3] == 255); // and the file has no alpha
    REQUIRE(must(got).rgba[4] == 127); // half black over white
    REQUIRE(must(got).rgba[8] == 10);
    REQUIRE(must(got).rgba[9] == 20);
    REQUIRE(must(got).rgba[10] == 30);
}

TEST_CASE("BMP writing is deterministic and refuses an empty picture", "[bmp]")
{
    const RasterImage img = bmpNoise(6, 6, 9);
    REQUIRE(bmpEncoded(img, bmp::Depth::Color8) == bmpEncoded(img, bmp::Depth::Color8));
    Bytes out{1, 2, 3};
    std::string error;
    REQUIRE_FALSE(bmp::encode(RasterImage{}, bmp::Depth::True24, out, error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(out == Bytes{1, 2, 3}); // left as it was
    RasterImage lying;
    lying.width = 4;
    lying.height = 4;
    lying.rgba.resize(10); // too few bytes for 4 x 4
    REQUIRE_FALSE(bmp::encode(lying, bmp::Depth::True24, out, error));
    REQUIRE(out == Bytes{1, 2, 3});
}

// ---- Reading what other programs write ----------------------------------------------------

TEST_CASE("BMP reading: a top-down file (negative height) is not flipped", "[bmp]")
{
    // 2 x 2, 24 bits. Stored top row first: red, green / blue, white.
    const Bytes px{0, 0, 255, 0, 255, 0, 0, 0, //
                   255, 0, 0, 255, 255, 255, 0, 0};
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpHand(2, -2, 24, 0, 0, {}, px), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255});
    // The same bytes bottom-up are upside down.
    const std::optional<RasterImage> flipped = bmpDecoded(bmpHand(2, 2, 24, 0, 0, {}, px), error);
    REQUIRE(flipped.has_value());
    REQUIRE(must(flipped).rgba[0] == 0);
    REQUIRE(must(flipped).rgba[2] == 255); // blue first
}

TEST_CASE("BMP reading: 32 bits without an alpha mask is opaque whatever the fourth byte says", "[bmp]")
{
    const Bytes px{10, 20, 30, 0, 40, 50, 60, 0x80}; // B G R X
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(bmpHand(2, 1, 32, 0, 0, {}, px), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{30, 20, 10, 255, 60, 50, 40, 255});
}

TEST_CASE("BMP reading: 32 bits with bit fields and an alpha mask keeps the alpha", "[bmp]")
{
    // BI_ALPHABITFIELDS in a 40-byte header: masks R, G, B, A follow it.
    const Bytes masks = bmpMasks({0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000});
    Bytes px;
    bmp::put32(px, 0x80102030); // alpha 128, r 0x10, g 0x20, b 0x30
    bmp::put32(px, 0xFFFFFFFF);
    std::string error;
    std::optional<RasterImage> got = bmpDecoded(bmpHand(2, 1, 32, 6, 0, masks, px), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{0x10, 0x20, 0x30, 0x80, 255, 255, 255, 255});

    // A V4 header (108 bytes) with BI_BITFIELDS: the masks are inside the header.
    Bytes v4 = bmpHand(2, 1, 32, 3, 0, {}, px, 108);
    setLe32(v4, 54, 0x00FF0000);
    setLe32(v4, 58, 0x0000FF00);
    setLe32(v4, 62, 0x000000FF);
    setLe32(v4, 66, 0xFF000000);
    got = bmpDecoded(v4, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{0x10, 0x20, 0x30, 0x80, 255, 255, 255, 255});
}

TEST_CASE("BMP reading: an alpha channel that is zero everywhere means opaque", "[bmp]")
{
    Bytes px;
    bmp::put32(px, 0x00102030);
    bmp::put32(px, 0x00405060);
    std::string error;
    const std::optional<RasterImage> got =
        bmpDecoded(bmpHand(2, 1, 32, 6, 0, bmpMasks({0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000}), px), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[3] == 255);
    REQUIRE(must(got).rgba[7] == 255);
    REQUIRE(must(got).rgba[0] == 0x10);
}

TEST_CASE("BMP reading: 16 bits, 5-5-5 by default and 5-6-5 with bit fields", "[bmp]")
{
    Bytes px; // 4 pixels, one row of 8 bytes
    for (std::uint32_t v : {0x7C00u, 0x03E0u, 0x001Fu, 0x7FFFu})
        bmp::put16(px, v);
    std::string error;
    std::optional<RasterImage> got = bmpDecoded(bmpHand(4, 1, 16, 0, 0, {}, px), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255});

    Bytes px565;
    for (std::uint32_t v : {0xF800u, 0x07E0u, 0x001Fu, 0xFFFFu})
        bmp::put16(px565, v);
    got = bmpDecoded(bmpHand(4, 1, 16, 3, 0, bmpMasks({0xF800, 0x07E0, 0x001F}), px565), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255});
}

TEST_CASE("BMP reading: palettes of 1, 4 and 8 bits, also with fewer colors than the depth allows", "[bmp]")
{
    auto pal = [](std::initializer_list<bmp::Rgb> colors)
    {
        Bytes p;
        for (const bmp::Rgb& c : colors)
            p.insert(p.end(), {c.b, c.g, c.r, 0});
        return p;
    };
    std::string error;
    // 1 bit, 10 pixels wide (two bytes and padding to 4): colors red and blue.
    std::optional<RasterImage> got = bmpDecoded(bmpHand(10, 1, 1, 0, 2, pal({{255, 0, 0}, {0, 0, 255}}), Bytes{0b10101010, 0b01000000, 0, 0}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 0);   // pixel 0 is index 1: blue
    REQUIRE(must(got).rgba[2] == 255);
    REQUIRE(must(got).rgba[4] == 255); // pixel 1 is index 0: red
    REQUIRE(must(got).rgba[6 * 4 + 2] == 255); // first byte 10101010: pixel 6 is 1 (blue), pixel 7 is 0 (red)
    REQUIRE(must(got).rgba[7 * 4 + 0] == 255);
    REQUIRE(must(got).rgba[8 * 4 + 0] == 255); // second byte 01000000: pixel 8 is 0 (red), pixel 9 is 1 (blue)
    REQUIRE(must(got).rgba[9 * 4 + 2] == 255);

    // 4 bits, 3 pixels: indices 2, 1, 0 (high nibble first).
    got = bmpDecoded(bmpHand(3, 1, 4, 0, 3, pal({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}), Bytes{0x21, 0x00, 0, 0}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 3);
    REQUIRE(must(got).rgba[4] == 2);
    REQUIRE(must(got).rgba[8] == 1);

    // 8 bits with only 2 colors in the palette, 2 pixels.
    got = bmpDecoded(bmpHand(2, 1, 8, 0, 2, pal({{9, 9, 9}, {7, 7, 7}}), Bytes{1, 0, 0, 0}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 7);
    REQUIRE(must(got).rgba[4] == 9);
}

TEST_CASE("BMP reading: the old 12-byte header, with its 3-byte palette entries", "[bmp]")
{
    Bytes b{'B', 'M'};
    bmp::put32(b, 0);
    bmp::put32(b, 0);
    bmp::put32(b, 14 + 12 + 6 + 4); // pixel data after two 3-byte palette entries
    bmp::put32(b, 12);
    bmp::put16(b, 2); // width
    bmp::put16(b, 1); // height
    bmp::put16(b, 1); // planes
    bmp::put16(b, 8); // bpp
    b.insert(b.end(), {0, 0, 255, /**/ 0, 255, 0}); // B G R twice: red, green
    b.insert(b.end(), {1, 0, 0, 0});
    // 8 bits: the palette of the old header always has 256 entries, so give it all of them.
    b.resize(14 + 12 + 256 * 3, 0);
    setLe32(b, 10, static_cast<std::uint32_t>(b.size()));
    b.insert(b.end(), {1, 0, 0, 0});
    std::string error;
    const std::optional<RasterImage> got = bmpDecoded(b, error);
    INFO(error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{0, 255, 0, 255, 255, 0, 0, 255});
}

TEST_CASE("BMP reading ignores bytes after the pixel rows", "[bmp]")
{
    Bytes b = bmpEncoded(bmpNoise(4, 4), bmp::Depth::True24);
    std::string error;
    const RasterImage want = must(bmpDecoded(b, error));
    b.insert(b.end(), {1, 2, 3, 4, 5});
    const std::optional<RasterImage> got = bmpDecoded(b, error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), want));
}

// ---- All or nothing -----------------------------------------------------------------------

TEST_CASE("BMP reading: every shorter file is refused, whatever the depth", "[bmp][robust]")
{
    const RasterImage img = bmpNoise(7, 4, 5);
    for (bmp::Depth depth : {bmp::Depth::Mono1, bmp::Depth::Color4, bmp::Depth::Color8, bmp::Depth::True24})
    {
        const Bytes full = bmpEncoded(img, depth);
        for (std::size_t n = 0; n < full.size(); ++n)
        {
            const Bytes cut(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(n));
            std::string error;
            INFO("depth " << bmp::bitsPerPixel(depth) << ", " << n << " of " << full.size() << " bytes");
            REQUIRE_FALSE(bmpDecoded(cut, error).has_value());
            REQUIRE_FALSE(error.empty());
        }
    }
}

TEST_CASE("BMP reading: corrupted files never crash and never return a broken picture", "[bmp][robust]")
{
    std::mt19937 rng(20260);
    for (bmp::Depth depth : {bmp::Depth::Mono1, bmp::Depth::Color4, bmp::Depth::Color8, bmp::Depth::True24})
    {
        const Bytes good = bmpEncoded(bmpNoise(9, 5, 11), depth);
        for (int round = 0; round < 1500; ++round)
        {
            Bytes b = good;
            const int hits = 1 + static_cast<int>(rng() % 4);
            for (int i = 0; i < hits; ++i)
                b[rng() % (round % 3 == 0 ? 60 : b.size())] = static_cast<std::uint8_t>(rng() & 0xFF); // often in the headers
            std::string error;
            const std::optional<RasterImage> got = bmpDecoded(b, error);
            if (got)
            {
                REQUIRE(must(got).valid());
                REQUIRE(static_cast<std::int64_t>(must(got).width) * must(got).height <= bmp::kMaxPixels);
            }
            else
                REQUIRE_FALSE(error.empty());
        }
    }
}

TEST_CASE("BMP reading: hostile headers are refused with a reason, before anything is made", "[bmp][robust]")
{
    const Bytes good = bmpEncoded(bmpNoise(4, 4), bmp::Depth::True24);
    auto with = [&good](auto edit)
    {
        Bytes b = good;
        edit(b);
        return b;
    };
    // Sizes: a header may claim anything, the file cannot hold it.
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 18, 0x7FFFFFFF); setLe32(b, 22, 0x7FFFFFFF); })), "too big"));
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 22, 0x80000000u); })), "too big")); // height INT_MIN
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 18, 100000); setLe32(b, 22, 100000); })), "too big"));
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 18, 8192); setLe32(b, 22, 8192); })), "cut off")); // exactly the limit, but not in the file
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 18, 0); })), "no size"));
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 22, 0); })), "no size"));
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 18, 0xFFFFFFFFu); })), "no size")); // width -1
    // The rest of the header.
    REQUIRE_FALSE(bmpError(with([](Bytes& b) { setLe16(b, 26, 2); })).empty()); // planes
    for (std::uint32_t bpp : {0u, 2u, 3u, 15u, 48u, 64u})
        REQUIRE(bmpContains(bmpError(with([bpp](Bytes& b) { setLe16(b, 28, bpp); })), "depth"));
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 30, 1); })), "RLE"));
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 30, 2); })), "RLE"));
    for (std::uint32_t c : {4u, 5u, 9u, 0xFFFFFFFFu})
        REQUIRE(bmpContains(bmpError(with([c](Bytes& b) { setLe32(b, 30, c); })), "compression"));
    for (std::uint32_t dib : {0u, 12u + 1u, 16u, 20u, 64u, 200u})
        REQUIRE_FALSE(bmpError(with([dib](Bytes& b) { setLe32(b, 14, dib); })).empty());
    // Where the pixels start.
    REQUIRE(bmpContains(bmpError(with([](Bytes& b) { setLe32(b, 10, 10); })), "wrong place"));
    REQUIRE(bmpContains(bmpError(with([&good](Bytes& b) { setLe32(b, 10, static_cast<std::uint32_t>(good.size()) + 1); })), "wrong place"));
    REQUIRE(bmpContains(bmpError(with([&good](Bytes& b) { setLe32(b, 10, static_cast<std::uint32_t>(good.size()) - 3); })), "cut off"));
    // Not a BMP at all.
    REQUIRE(bmpContains(bmpError(Bytes{}), "Not a BMP"));
    REQUIRE(bmpContains(bmpError(Bytes{'B'}), "Not a BMP"));
    REQUIRE(bmpContains(bmpError(Bytes{'B', 'M'}), "cut off"));
    REQUIRE(bmpContains(bmpError(Bytes{'P', 'N', 'G'}), "Not a BMP"));
}

TEST_CASE("BMP reading: palettes and masks that cannot be right are refused", "[bmp][robust]")
{
    Bytes pal(8, 0); // two colors
    // More colors than the depth has.
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 1, 0, 3, Bytes(12, 0), Bytes{0, 0, 0, 0})), "palette"));
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 8, 0, 257, pal, Bytes{0, 0, 0, 0})), "palette"));
    // The palette runs off the end of the file.
    Bytes cut = bmpHand(2, 1, 8, 0, 256, pal, Bytes{0, 0, 0, 0});
    REQUIRE(bmpContains(bmpError(cut), "cut off"));
    // A pixel points past the palette.
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 8, 0, 2, pal, Bytes{0, 5, 0, 0})), "not in its palette"));
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 4, 0, 2, pal, Bytes{0x0F, 0, 0, 0})), "not in its palette"));
    // Bit fields: empty, with a gap, wider than the pixel, or the masks missing.
    Bytes px(8, 0);
    REQUIRE(bmpContains(bmpError(bmpHand(4, 1, 16, 3, 0, bmpMasks({0, 0x07E0, 0x001F}), px)), "masks"));
    REQUIRE(bmpContains(bmpError(bmpHand(4, 1, 16, 3, 0, bmpMasks({0x00FF, 0x0F00, 0x1010}), px)), "masks"));
    REQUIRE(bmpContains(bmpError(bmpHand(4, 1, 16, 3, 0, bmpMasks({0x1F0000, 0x07E0, 0x001F}), px)), "masks"));
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 32, 3, 0, bmpMasks({0x00FF0000, 0x00FF00FF, 0x000000FF}), Bytes(8, 0))), "masks"));
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 32, 3, 0, {}, Bytes(8, 0))), "cut off")); // masks not in the file
    // Bit fields make no sense for 24 bits or palettes.
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 24, 3, 0, bmpMasks({0xFF0000, 0xFF00, 0xFF}), Bytes(8, 0))), "compression"));
    REQUIRE(bmpContains(bmpError(bmpHand(2, 1, 8, 3, 0, bmpMasks({0xFF0000, 0xFF00, 0xFF}), Bytes(8, 0))), "compression"));
}

// ---- The codec that routes to it ----------------------------------------------------------

TEST_CASE("BuiltinFormatsCodec: BMP is its own, PNG and JPEG go to the platform codec", "[bmp][codec]")
{
    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    const RasterImage img = bmpNoise(5, 3, 2);
    std::string error;

    Bytes bmpBytes;
    REQUIRE(codec.encode(img, ImageFormat::Bmp24, 90, bmpBytes, error));
    REQUIRE(bmpBytes[0] == 'B');
    REQUIRE(bmpBytes[1] == 'M');
    REQUIRE(base.lastQuality == 0); // the platform codec was not asked
    std::optional<RasterImage> got = codec.decode(bmpBytes, error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));

    Bytes png;
    REQUIRE(codec.encode(img, ImageFormat::Png, 90, png, error));
    REQUIRE(png[0] == 'P'); // the fake's PNG
    Bytes jpg;
    REQUIRE(codec.encode(img, ImageFormat::Jpeg, 73, jpg, error));
    REQUIRE(jpg[0] == 'J');
    REQUIRE(base.lastQuality == 73);
    got = codec.decode(png, error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));

    REQUIRE_FALSE(codec.decode(Bytes{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, error).has_value());
    REQUIRE(error == "not a fake picture"); // the platform's own reason
}

TEST_CASE("BuiltinFormatsCodec: every BMP save type writes the depth it names", "[bmp][codec]")
{
    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    const RasterImage img = bmpNoise(6, 6, 4);
    struct Case { ImageFormat format; unsigned bpp; };
    for (const Case c : {Case{ImageFormat::Bmp1, 1}, Case{ImageFormat::Bmp4, 4}, Case{ImageFormat::Bmp8, 8}, Case{ImageFormat::Bmp24, 24}})
    {
        Bytes out;
        std::string error;
        REQUIRE(codec.encode(img, c.format, 90, out, error));
        REQUIRE(bmp::le16(out, 28) == c.bpp);
        REQUIRE(isBmp(c.format));
        const std::optional<RasterImage> got = codec.decode(out, error);
        REQUIRE(got.has_value());
        REQUIRE(must(got).width == 6);
        REQUIRE(must(got).height == 6);
    }
    REQUIRE_FALSE(isBmp(ImageFormat::Png));
    REQUIRE_FALSE(isBmp(ImageFormat::Jpeg));
    Bytes out{9};
    std::string error;
    REQUIRE_FALSE(codec.encode(RasterImage{}, ImageFormat::Bmp24, 90, out, error));
    REQUIRE(out == Bytes{9});
}

TEST_CASE("imagefile: .bmp and .dib names save a 24-bit BMP, any case", "[bmp][imagefile]")
{
    REQUIRE(imagefile::formatForPath("a.bmp") == ImageFormat::Bmp24);
    REQUIRE(imagefile::formatForPath("/x/y/PICTURE.BMP") == ImageFormat::Bmp24);
    REQUIRE(imagefile::formatForPath("a.Dib") == ImageFormat::Bmp24);
    REQUIRE(imagefile::formatForPath("a.bmp.png") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("bmp") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("a.jpg") == ImageFormat::Jpeg);
}

TEST_CASE("imagefile: a BMP saved and opened again is the same picture; a bad one leaves nothing", "[bmp][imagefile]")
{
    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    Bitmap b(11, 6, Rgba8{255, 255, 255, 255});
    b.at(0, 0) = Rgba8{1, 2, 3, 255};
    b.at(10, 5) = Rgba8{200, 100, 50, 255};
    const std::string path = tempPath("paint_test_bmp_roundtrip.bmp");
    std::string error;
    REQUIRE(imagefile::save(b, path, codec, error));
    const std::optional<Bitmap> got = imagefile::open(path, codec, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).width() == 11);
    REQUIRE(must(got).height() == 6);
    REQUIRE(must(got).at(0, 0) == (Rgba8{1, 2, 3, 255}));
    REQUIRE(must(got).at(10, 5) == (Rgba8{200, 100, 50, 255}));
    REQUIRE(must(got).at(5, 3) == (Rgba8{255, 255, 255, 255}));

    // The same file cut short: refused, with the reason, and nothing opened.
    std::vector<std::uint8_t> bytes;
    {
        std::ifstream in(path, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    bytes.resize(bytes.size() - 5);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE(bmpContains(error, "cut off"));
    std::filesystem::remove(path);
}
