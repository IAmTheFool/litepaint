// GIF: the LZW coder, the median-cut quantizer, the writer, the reader and the routing codec
// (core/image/gif_*.hpp). No liteui. Uses a few helpers of cases/bmp.inc (Bytes, bmpNoise,
// bmpMade, samePixels, setLe16), which must come first.

namespace
{
// ---- Making GIFs by hand --------------------------------------------------------------------

struct GifFrame
{
    int left = 0, top = 0, w = 0, h = 0;
    Bytes indices;        // w * h, rows top to bottom (in picture order)
    Bytes localPalette;   // RGB triples; empty: none
    bool interlaced = false;
    int minCode = 2;
    Bytes gce;            // a graphic control extension block body (4 bytes), or empty
};

// The row order an interlaced frame is stored in, worked out here on its own from the four passes.
std::vector<int> gifInterlaceOrder(int h)
{
    std::vector<int> rows;
    for (const auto& [start, step] : {std::pair{0, 8}, std::pair{4, 8}, std::pair{2, 4}, std::pair{1, 2}})
        for (int y = start; y < h; y += step)
            rows.push_back(y);
    return rows;
}

void gifBlocks(Bytes& out, const Bytes& data)
{
    for (std::size_t at = 0; at < data.size(); at += 255)
    {
        const std::size_t n = std::min<std::size_t>(255, data.size() - at);
        out.push_back(static_cast<std::uint8_t>(n));
        out.insert(out.end(), data.begin() + static_cast<std::ptrdiff_t>(at), data.begin() + static_cast<std::ptrdiff_t>(at + n));
    }
    out.push_back(0);
}

Bytes gifFrameBytes(const GifFrame& f)
{
    Bytes b;
    if (!f.gce.empty())
    {
        b.insert(b.end(), {0x21, 0xF9, 4});
        b.insert(b.end(), f.gce.begin(), f.gce.end());
        b.push_back(0);
    }
    b.push_back(0x2C);
    bmp::put16(b, static_cast<std::uint32_t>(f.left));
    bmp::put16(b, static_cast<std::uint32_t>(f.top));
    bmp::put16(b, static_cast<std::uint32_t>(f.w));
    bmp::put16(b, static_cast<std::uint32_t>(f.h));
    unsigned flags = f.interlaced ? 0x40u : 0u;
    if (!f.localPalette.empty())
    {
        int bits = 1;
        while ((std::size_t{1} << bits) * 3 < f.localPalette.size())
            ++bits;
        flags |= 0x80u | static_cast<unsigned>(bits - 1);
    }
    b.push_back(static_cast<std::uint8_t>(flags));
    if (!f.localPalette.empty())
    {
        Bytes pal = f.localPalette;
        int bits = 1;
        while ((std::size_t{1} << bits) * 3 < pal.size())
            ++bits;
        pal.resize((std::size_t{1} << bits) * 3, 0);
        b.insert(b.end(), pal.begin(), pal.end());
    }
    b.push_back(static_cast<std::uint8_t>(f.minCode));
    Bytes stored;
    if (f.interlaced)
        for (int y : gifInterlaceOrder(f.h))
        {
            const auto row = f.indices.begin() + static_cast<std::ptrdiff_t>(y) * f.w;
            stored.insert(stored.end(), row, row + f.w);
        }
    else
        stored = f.indices;
    gifBlocks(b, gif::lzwEncode(stored, f.minCode));
    return b;
}

// A whole file: header, screen, global palette (RGB triples, padded to a power of two), `before`
// (extensions), the frames, and the trailer when `trailer`.
Bytes gifHand(int screenW, int screenH, const Bytes& globalPalette, const std::vector<GifFrame>& frames,
              const Bytes& before = {}, bool trailer = true, const char* version = "GIF89a")
{
    Bytes b(version, version + 6);
    bmp::put16(b, static_cast<std::uint32_t>(screenW));
    bmp::put16(b, static_cast<std::uint32_t>(screenH));
    Bytes pal = globalPalette;
    int bits = 1;
    while ((std::size_t{1} << bits) * 3 < pal.size())
        ++bits;
    b.push_back(pal.empty() ? 0 : static_cast<std::uint8_t>(0x80 | (7 << 4) | (bits - 1)));
    b.push_back(0);
    b.push_back(0);
    if (!pal.empty())
    {
        pal.resize((std::size_t{1} << bits) * 3, 0);
        b.insert(b.end(), pal.begin(), pal.end());
    }
    b.insert(b.end(), before.begin(), before.end());
    for (const GifFrame& f : frames)
    {
        const Bytes fb = gifFrameBytes(f);
        b.insert(b.end(), fb.begin(), fb.end());
    }
    if (trailer)
        b.push_back(0x3B);
    return b;
}

// red, green, blue, white
Bytes gifRgbPalette() { return {255, 0, 0, /**/ 0, 255, 0, /**/ 0, 0, 255, /**/ 255, 255, 255}; }

std::optional<RasterImage> gifDecoded(const Bytes& b, std::string& error) { return gif::decode(b, error); }

std::string gifError(const Bytes& b)
{
    std::string error;
    const std::optional<RasterImage> got = gif::decode(b, error);
    REQUIRE_FALSE(got.has_value());
    REQUIRE_FALSE(error.empty());
    return error;
}

Bytes gifEncoded(const RasterImage& img)
{
    Bytes out;
    std::string error;
    REQUIRE(gif::encode(img, out, error));
    REQUIRE(error.empty());
    return out;
}

// n pixels from a mix of runs and noise below `limit`, for the coder tests.
Bytes gifIndices(std::size_t n, unsigned limit, int kind, unsigned seed = 1)
{
    std::mt19937 rng(seed);
    Bytes px(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        unsigned v = 0;
        switch (kind)
        {
        case 0: v = static_cast<unsigned>(rng() % limit); break;      // noise
        case 1: v = 0; break;                                         // one long run
        case 2: v = static_cast<unsigned>(i / 7) % limit; break;      // short runs
        case 3: v = i % 2 != 0 ? 1u : 0u; break;                      // alternating
        case 4: v = static_cast<unsigned>(i * i / 13) % limit; break; // slow then fast
        default: v = rng() % 10 == 0 ? static_cast<unsigned>(rng() % limit) : 3u % limit; break; // mostly one value
        }
        px[i] = static_cast<std::uint8_t>(v);
    }
    return px;
}
} // namespace

// ---- LZW ----------------------------------------------------------------------------------

TEST_CASE("GIF LZW: the sample of the GIF89a specification", "[gif][lzw]")
{
    // The 10 x 10 picture of the specification (colour indices 0 to 3), minimum code size 2, and
    // its LZW data as the specification lists it.
    const Bytes lzwData{0x8C, 0x2D, 0x99, 0x87, 0x2A, 0x1C, 0xDC, 0x33, 0xA0, 0x02, 0x75, 0xEC, 0x95, 0xFA, 0xA8, 0xDE, 0x60, 0x8C, 0x04, 0x91, 0x4C, 0x01};
    const Bytes picture{1, 1, 1, 1, 1, 2, 2, 2, 2, 2, //
                        1, 1, 1, 1, 1, 2, 2, 2, 2, 2, //
                        1, 1, 1, 1, 1, 2, 2, 2, 2, 2, //
                        1, 1, 1, 0, 0, 0, 0, 2, 2, 2, //
                        1, 1, 1, 0, 0, 0, 0, 2, 2, 2, //
                        2, 2, 2, 0, 0, 0, 0, 1, 1, 1, //
                        2, 2, 2, 0, 0, 0, 0, 1, 1, 1, //
                        2, 2, 2, 2, 2, 1, 1, 1, 1, 1, //
                        2, 2, 2, 2, 2, 1, 1, 1, 1, 1, //
                        2, 2, 2, 2, 2, 1, 1, 1, 1, 1};
    Bytes out;
    std::string error;
    REQUIRE(gif::lzwDecode(lzwData, 2, picture.size(), out, error));
    REQUIRE(out == picture);
    // Our writer makes the same bytes the specification shows.
    REQUIRE(gif::lzwEncode(picture, 2) == lzwData);
}

TEST_CASE("GIF LZW: round trips for every code size and several kinds of data, past table resets", "[gif][lzw]")
{
    for (int minSize = 2; minSize <= 8; ++minSize)
        for (int kind = 0; kind < 6; ++kind)
            for (std::size_t n : {1uz, 2uz, 3uz, 100uz, 5000uz, 120000uz})
            {
                const Bytes px = gifIndices(n, 1u << minSize, kind, static_cast<unsigned>(minSize * 10 + kind));
                const Bytes data = gif::lzwEncode(px, minSize);
                Bytes back;
                std::string error;
                INFO("code size " << minSize << ", kind " << kind << ", " << n << " pixels: " << error);
                REQUIRE(gif::lzwDecode(data, minSize, px.size(), back, error));
                REQUIRE(back == px);
            }
}

TEST_CASE("GIF LZW: empty input, determinism, and pixels past `total` are ignored", "[gif][lzw]")
{
    const Bytes none = gif::lzwEncode(Bytes{}, 2);
    Bytes back;
    std::string error;
    REQUIRE(gif::lzwDecode(none, 2, 0, back, error));
    REQUIRE(back.empty());

    const Bytes px = gifIndices(5000, 16, 2, 9);
    REQUIRE(gif::lzwEncode(px, 4) == gif::lzwEncode(px, 4));
    REQUIRE(gif::lzwDecode(gif::lzwEncode(px, 4), 4, 10, back, error)); // the first 10 of 5000
    REQUIRE(back == Bytes(px.begin(), px.begin() + 10));
}

TEST_CASE("GIF LZW: a shorter stream is refused or gives exactly the pixels asked for", "[gif][lzw][robust]")
{
    const Bytes px = gifIndices(3000, 32, 0, 4);
    const Bytes data = gif::lzwEncode(px, 5);
    for (std::size_t n = 0; n < data.size(); ++n)
    {
        Bytes back;
        std::string error;
        const bool ok = gif::lzwDecode(std::span<const std::uint8_t>(data.data(), n), 5, px.size(), back, error);
        INFO(n << " of " << data.size() << " bytes");
        if (ok)
            REQUIRE(back == px);
        else
        {
            REQUIRE_FALSE(error.empty());
            REQUIRE(back.empty());
        }
    }
}

TEST_CASE("GIF LZW: corrupted streams never crash and never give the wrong amount", "[gif][lzw][robust]")
{
    std::mt19937 rng(77);
    for (int minSize : {2, 4, 8})
    {
        const Bytes good = gif::lzwEncode(gifIndices(4000, 1u << minSize, 0, 3), minSize);
        for (int round = 0; round < 1500; ++round)
        {
            Bytes data = good;
            for (int i = 0, hits = 1 + static_cast<int>(rng() % 4); i < hits; ++i)
                data[rng() % data.size()] = static_cast<std::uint8_t>(rng() & 0xFF);
            Bytes back;
            std::string error;
            if (gif::lzwDecode(data, minSize, 4000, back, error))
                REQUIRE(back.size() == 4000);
            else
                REQUIRE_FALSE(error.empty());
        }
    }
}

TEST_CASE("GIF LZW: invalid input and bombs are refused with a reason", "[gif][lzw][robust]")
{
    Bytes out;
    std::string error;
    for (int bad : {0, 1, 9, -3})
    {
        REQUIRE_FALSE(gif::lzwDecode(Bytes{0, 0, 0}, bad, 4, out, error));
        REQUIRE_FALSE(error.empty());
    }
    // The first code after a clear must be a plain index: code 5 with code size 2 is not.
    // clear(4) = 100, then 5 = 101, in 3 bits, least significant first: 0b101'100 = 0x2C.
    REQUIRE_FALSE(gif::lzwDecode(Bytes{0x2C, 0x00}, 2, 4, out, error));
    // A code beyond the next free one: clear(4), 0, 7 -> bits 100, 000, 111 = 0b111'000'100 = 0x1C4.
    REQUIRE_FALSE(gif::lzwDecode(Bytes{0xC4, 0x01}, 2, 4, out, error));
    // Ten bytes cannot honestly make 67 million pixels, and nothing is allocated for them.
    REQUIRE_FALSE(gif::lzwDecode(Bytes(10, 0x55), 8, std::size_t{1} << 26, out, error));
    REQUIRE(error.find("cut off") != std::string::npos);
    REQUIRE(out.empty());
    REQUIRE(out.capacity() < 1000);
}

// ---- The quantizer ----------------------------------------------------------------------------

TEST_CASE("GIF quantizer: up to 256 colours the palette is exactly the picture's colours", "[gif][quantize]")
{
    // 3 colours, in order of first appearance.
    RasterImage img = bmpMade(4, 2, [](int x, int y) { return (x + y) % 3 == 0 ? bmp::Rgb{10, 20, 30} : (x + y) % 3 == 1 ? bmp::Rgb{200, 0, 0} : bmp::Rgb{0, 99, 255}; });
    gif::Quantized q = gif::quantize(img);
    REQUIRE(q.palette.size() == 3);
    REQUIRE(q.palette[0].r == 10);
    REQUIRE(q.palette[1].r == 200);
    REQUIRE(q.palette[2].b == 255);
    REQUIRE(q.indices.size() == 8);
    for (std::size_t i = 0; i < 8; ++i)
    {
        REQUIRE(q.palette[q.indices[i]].r == img.rgba[i * 4]);
        REQUIRE(q.palette[q.indices[i]].g == img.rgba[i * 4 + 1]);
        REQUIRE(q.palette[q.indices[i]].b == img.rgba[i * 4 + 2]);
    }
    // One colour: a palette of one.
    REQUIRE(gif::quantize(bmpMade(5, 5, [](int, int) { return bmp::Rgb{7, 8, 9}; })).palette.size() == 1);
}

TEST_CASE("GIF quantizer: 256 colours stay exact, 257 go to median cut", "[gif][quantize]")
{
    auto withColors = [](int n) { return bmpMade(n, 1, [](int x, int) { return bmp::Rgb{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(255 - x), static_cast<std::uint8_t>(x * 7)}; }); };
    const RasterImage exact = withColors(256);
    gif::Quantized q = gif::quantize(exact);
    REQUIRE(q.palette.size() == 256);
    for (std::size_t i = 0; i < 256; ++i)
        REQUIRE(q.palette[q.indices[i]].g == exact.rgba[i * 4 + 1]);

    const RasterImage over = bmpMade(257, 1, [](int x, int) { return bmp::Rgb{static_cast<std::uint8_t>(x % 256), static_cast<std::uint8_t>(255 - x % 256), static_cast<std::uint8_t>(x / 2)}; });
    q = gif::quantize(over);
    REQUIRE(q.palette.size() <= 256);
    REQUIRE(q.indices.size() == 257);
}

TEST_CASE("GIF quantizer: median cut keeps a gradient close and every index valid", "[gif][quantize]")
{
    const RasterImage g = bmpMade(256, 256, [](int x, int y) { return bmp::Rgb{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y), static_cast<std::uint8_t>((x + y) / 2)}; });
    const gif::Quantized q = gif::quantize(g);
    REQUIRE(q.palette.size() == 256);
    double sum = 0;
    int worst = 0;
    for (std::size_t i = 0; i < q.indices.size(); ++i)
    {
        REQUIRE(q.indices[i] < q.palette.size());
        const imgcolor::Rgb c = q.palette[q.indices[i]];
        for (int ch = 0; ch < 3; ++ch)
        {
            const int want = g.rgba[i * 4 + static_cast<std::size_t>(ch)];
            const int got = ch == 0 ? c.r : ch == 1 ? c.g : c.b;
            sum += std::abs(want - got);
            worst = std::max(worst, std::abs(want - got));
        }
    }
    REQUIRE(sum / (3.0 * static_cast<double>(q.indices.size())) < 5.0); // measured: 3.6
    REQUIRE(worst <= 12);                                                  // measured: 8
}

TEST_CASE("GIF quantizer: two separate groups of colours get colours of their own", "[gif][quantize]")
{
    // 300 shades of red-orange on the top row, 300 of blue on the bottom: far more colours than
    // the palette holds, in two places far apart.
    const RasterImage img = bmpMade(300, 2, [](int x, int y) { return y == 0 ? bmp::Rgb{static_cast<std::uint8_t>(200 + x % 50), static_cast<std::uint8_t>(x % 40), 10} : bmp::Rgb{10, static_cast<std::uint8_t>(x % 40), static_cast<std::uint8_t>(200 + x % 50)}; });
    const gif::Quantized q = gif::quantize(img);
    for (std::size_t i = 0; i < 600; ++i)
    {
        const imgcolor::Rgb c = q.palette[q.indices[i]];
        REQUIRE(std::abs(int{c.r} - int{img.rgba[i * 4]}) <= 8);
        REQUIRE(std::abs(int{c.b} - int{img.rgba[i * 4 + 2]}) <= 8);
    }
}

TEST_CASE("GIF quantizer: fewer colours asked for, deterministic, transparent means white", "[gif][quantize]")
{
    const RasterImage img = bmpNoise(30, 30, 5);
    gif::Quantized q = gif::quantize(img, 4);
    REQUIRE(q.palette.size() <= 4);
    for (std::uint8_t i : q.indices)
        REQUIRE(i < q.palette.size());
    REQUIRE(gif::quantize(img, 4).indices == q.indices);
    REQUIRE(gif::quantize(img).palette.size() <= 256);

    RasterImage clear;
    clear.width = 2;
    clear.height = 1;
    clear.rgba = {0, 0, 0, 0, 50, 60, 70, 0};
    q = gif::quantize(clear);
    REQUIRE(q.palette.size() == 1);
    REQUIRE(q.palette[0].r == 255);
    REQUIRE(q.palette[0].g == 255);
    REQUIRE(q.palette[0].b == 255);
}

// ---- The writer ----------------------------------------------------------------------------

TEST_CASE("GIF writing: header, colour table, picture block and trailer", "[gif]")
{
    struct Case { int colors; unsigned tableEntries; int minCode; };
    for (const Case c : {Case{1, 2, 2}, Case{2, 2, 2}, Case{3, 4, 2}, Case{5, 8, 3}, Case{17, 32, 5}, Case{256, 256, 8}})
    {
        const RasterImage img = bmpMade(c.colors, 3, [](int x, int) { return bmp::Rgb{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(x * 3), static_cast<std::uint8_t>(255 - x)}; });
        const Bytes b = gifEncoded(img);
        INFO(c.colors << " colours");
        REQUIRE(std::string(b.begin(), b.begin() + 6) == "GIF89a");
        REQUIRE(bmp::le16(b, 6) == static_cast<unsigned>(c.colors));
        REQUIRE(bmp::le16(b, 8) == 3);
        REQUIRE((b[10] & 0x80) != 0);                                    // a global table
        REQUIRE((2u << (b[10] & 7)) == c.tableEntries);                   // as many entries as the field says
        const std::size_t imageAt = 13 + c.tableEntries * 3;
        REQUIRE(b[imageAt] == 0x2C);
        REQUIRE(bmp::le16(b, imageAt + 5) == static_cast<unsigned>(c.colors)); // the frame is the whole screen
        REQUIRE(b[imageAt + 9] == 0);                                     // no local table, not interlaced
        REQUIRE(b[imageAt + 10] == c.minCode);
        std::size_t at = imageAt + 11;
        while (b[at] != 0) // sub-blocks, none longer than 255
            at += 1u + b[at];
        REQUIRE(at + 2 == b.size());
        REQUIRE(b.back() == 0x3B);
    }
}

TEST_CASE("GIF writing: a picture of up to 256 colours comes back exactly, at every kind of size", "[gif]")
{
    for (auto [w, h, colors] : {std::tuple{1, 1, 1}, std::tuple{2, 2, 2}, std::tuple{7, 5, 4}, std::tuple{33, 17, 17}, std::tuple{64, 64, 200}, std::tuple{300, 200, 256}, std::tuple{500, 400, 256}})
    {
        std::mt19937 rng(static_cast<unsigned>(w * 31 + h));
        std::vector<bmp::Rgb> pal;
        for (int i = 0; i < colors; ++i)
            pal.push_back({static_cast<std::uint8_t>(rng() & 255), static_cast<std::uint8_t>(rng() & 255), static_cast<std::uint8_t>(rng() & 255)});
        const RasterImage img = bmpMade(w, h, [&](int, int) { return pal[rng() % pal.size()]; });
        std::string error;
        const std::optional<RasterImage> got = gifDecoded(gifEncoded(img), error);
        INFO(w << " x " << h << ", " << colors << " colours: " << error);
        REQUIRE(got.has_value());
        REQUIRE(samePixels(must(got), img)); // the colours are a palette's, so nothing is lost
    }
}

TEST_CASE("GIF writing: a picture with many colours keeps its size and stays close", "[gif]")
{
    const RasterImage g = bmpMade(160, 120, [](int x, int y) { return bmp::Rgb{static_cast<std::uint8_t>(x * 255 / 159), static_cast<std::uint8_t>(y * 255 / 119), 128}; });
    std::string error;
    const std::optional<RasterImage> got = gifDecoded(gifEncoded(g), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).width == 160);
    REQUIRE(must(got).height == 120);
    int worst = 0;
    for (std::size_t i = 0; i < g.rgba.size(); ++i)
        if (i % 4 != 3)
            worst = std::max(worst, std::abs(int{g.rgba[i]} - int{must(got).rgba[i]}));
    REQUIRE(worst <= 12);
    for (std::size_t i = 3; i < must(got).rgba.size(); i += 4)
        REQUIRE(must(got).rgba[i] == 255); // opaque
}

TEST_CASE("GIF writing is deterministic, lays transparent pixels over white, and refuses the impossible", "[gif]")
{
    const RasterImage img = bmpNoise(40, 40, 8);
    REQUIRE(gifEncoded(img) == gifEncoded(img));

    RasterImage clear;
    clear.width = 2;
    clear.height = 1;
    clear.rgba = {0, 0, 0, 0, 10, 20, 30, 255};
    std::string error;
    const std::optional<RasterImage> got = gifDecoded(gifEncoded(clear), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 255, 255, 255, 10, 20, 30, 255});

    Bytes out{1, 2};
    REQUIRE_FALSE(gif::encode(RasterImage{}, out, error));
    REQUIRE_FALSE(error.empty());
    RasterImage wide;
    wide.width = 65536;
    wide.height = 1;
    wide.rgba.assign(std::size_t{65536} * 4, 255);
    REQUIRE_FALSE(gif::encode(wide, out, error));
    REQUIRE(out == Bytes{1, 2}); // left as it was
}

// ---- The reader: what other programs write --------------------------------------------------

TEST_CASE("GIF reading: GIF87a and GIF89a, a plain picture", "[gif]")
{
    GifFrame f;
    f.w = 3;
    f.h = 2;
    f.indices = {0, 1, 2, 3, 2, 1};
    for (const char* version : {"GIF87a", "GIF89a"})
    {
        std::string error;
        const std::optional<RasterImage> got = gifDecoded(gifHand(3, 2, gifRgbPalette(), {f}, {}, true, version), error);
        INFO(version << " " << error);
        REQUIRE(got.has_value());
        REQUIRE(must(got).width == 3);
        REQUIRE(must(got).height == 2);
        REQUIRE(must(got).rgba == Bytes{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, //
                                        255, 255, 255, 255, 0, 0, 255, 255, 0, 255, 0, 255});
    }
}

TEST_CASE("GIF reading: a local colour table wins over the global one, and can stand alone", "[gif]")
{
    GifFrame f;
    f.w = 2;
    f.h = 1;
    f.indices = {0, 1};
    f.localPalette = {9, 9, 9, /**/ 1, 2, 3};
    std::string error;
    std::optional<RasterImage> got = gifDecoded(gifHand(2, 1, gifRgbPalette(), {f}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{9, 9, 9, 255, 1, 2, 3, 255});
    got = gifDecoded(gifHand(2, 1, {}, {f}), error); // no global table at all
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{9, 9, 9, 255, 1, 2, 3, 255});
}

TEST_CASE("GIF reading: an interlaced picture is put back in order", "[gif]")
{
    for (int h : {1, 2, 3, 5, 8, 9, 11, 16, 17, 30})
    {
        GifFrame f;
        f.w = 3;
        f.h = h;
        f.interlaced = true;
        for (int y = 0; y < h; ++y)
            f.indices.insert(f.indices.end(), 3, static_cast<std::uint8_t>(y % 4)); // row y is filled with y % 4
        std::string error;
        const std::optional<RasterImage> got = gifDecoded(gifHand(3, h, gifRgbPalette(), {f}), error);
        INFO("height " << h << ": " << error);
        REQUIRE(got.has_value());
        for (int y = 0; y < h; ++y)
        {
            const Bytes pal = gifRgbPalette();
            const std::size_t k = static_cast<std::size_t>(y % 4) * 3;
            const bmp::Rgb want{pal[k], pal[k + 1], pal[k + 2]};
            for (int x = 0; x < 3; ++x)
            {
                const std::size_t at = (static_cast<std::size_t>(y) * 3 + static_cast<std::size_t>(x)) * 4;
                REQUIRE(must(got).rgba[at] == want.r);
                REQUIRE(must(got).rgba[at + 1] == want.g);
                REQUIRE(must(got).rgba[at + 2] == want.b);
            }
        }
    }
}

TEST_CASE("GIF reading: the transparent colour has alpha 0, every other pixel is opaque", "[gif]")
{
    GifFrame f;
    f.w = 4;
    f.h = 1;
    f.indices = {0, 1, 2, 1};
    f.gce = {0x01, 0x00, 0x00, 0x01}; // flags: transparent colour used; index 1
    std::string error;
    const std::optional<RasterImage> got = gifDecoded(gifHand(4, 1, gifRgbPalette(), {f}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[3] == 255);
    REQUIRE(must(got).rgba[7] == 0);
    REQUIRE(must(got).rgba[11] == 255);
    REQUIRE(must(got).rgba[15] == 0);

    f.gce = {0x00, 0x00, 0x00, 0x01}; // the same colour number, but the flag is off
    const std::optional<RasterImage> plain = gifDecoded(gifHand(4, 1, gifRgbPalette(), {f}), error);
    REQUIRE(plain.has_value());
    REQUIRE(must(plain).rgba[7] == 255);
}

TEST_CASE("GIF reading: a frame smaller than the screen sits where it says, the rest is transparent", "[gif]")
{
    GifFrame f;
    f.left = 2;
    f.top = 1;
    f.w = 2;
    f.h = 2;
    f.indices = {0, 1, 2, 3};
    std::string error;
    const std::optional<RasterImage> got = gifDecoded(gifHand(6, 4, gifRgbPalette(), {f}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).width == 6);
    REQUIRE(must(got).height == 4);
    auto px = [&](int x, int y, int ch) { return must(got).rgba[(static_cast<std::size_t>(y) * 6 + static_cast<std::size_t>(x)) * 4 + static_cast<std::size_t>(ch)]; };
    REQUIRE(px(0, 0, 3) == 0);
    REQUIRE(px(2, 1, 0) == 255); // red
    REQUIRE(px(2, 1, 3) == 255);
    REQUIRE(px(3, 1, 1) == 255); // green
    REQUIRE(px(2, 2, 2) == 255); // blue
    REQUIRE(px(3, 2, 0) == 255); // white
    REQUIRE(px(4, 1, 3) == 0);
    REQUIRE(px(5, 3, 3) == 0);
}

TEST_CASE("GIF reading: a screen of size 0, or a frame that goes past it, still gives the whole frame", "[gif]")
{
    GifFrame f;
    f.left = 1;
    f.top = 1;
    f.w = 3;
    f.h = 2;
    f.indices = {0, 0, 0, 1, 1, 1};
    std::string error;
    std::optional<RasterImage> got = gifDecoded(gifHand(0, 0, gifRgbPalette(), {f}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).width == 4);
    REQUIRE(must(got).height == 3);
    got = gifDecoded(gifHand(2, 2, gifRgbPalette(), {f}), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).width == 4);
    REQUIRE(must(got).height == 3);
    const std::size_t last = (std::size_t{2} * 4 + 3) * 4; // the last pixel of the frame, green
    REQUIRE(must(got).rgba[last] == 0);
    REQUIRE(must(got).rgba[last + 1] == 255);
}

TEST_CASE("GIF reading: only the first picture, and extensions before it are skipped", "[gif]")
{
    GifFrame first, second;
    first.w = second.w = 2;
    first.h = second.h = 1;
    first.indices = {0, 0};
    second.indices = {1, 1};
    Bytes ext;
    ext.insert(ext.end(), {0x21, 0xFE, 5, 'h', 'e', 'l', 'l', 'o', 0});                     // comment
    ext.insert(ext.end(), {0x21, 0xFF, 11, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 3, 1, 0, 0, 0}); // application
    ext.insert(ext.end(), {0x21, 0x01, 12, 0, 0, 0, 0, 8, 0, 8, 0, 1, 1, 0, 0, 2, 'h', 'i', 0}); // plain text
    std::string error;
    const std::optional<RasterImage> got = gifDecoded(gifHand(2, 1, gifRgbPalette(), {first, second}, ext), error);
    INFO(error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 0, 0, 255, 255, 0, 0, 255}); // red, red: the first frame
}

TEST_CASE("GIF reading: a file that ends after the picture without the trailer is fine", "[gif]")
{
    GifFrame f;
    f.w = 2;
    f.h = 1;
    f.indices = {1, 2};
    std::string error;
    REQUIRE(gifDecoded(gifHand(2, 1, gifRgbPalette(), {f}, {}, false), error).has_value());
}

TEST_CASE("GIF reading: a code size of 1 to 8 for the data, whatever the palette size", "[gif]")
{
    for (int minCode = 2; minCode <= 8; ++minCode)
    {
        GifFrame f;
        f.w = 9;
        f.h = 4;
        f.minCode = minCode;
        f.indices = gifIndices(36, 4, 2); // indices 0 to 3 only
        std::string error;
        const std::optional<RasterImage> got = gifDecoded(gifHand(9, 4, gifRgbPalette(), {f}), error);
        INFO("code size " << minCode << " " << error);
        REQUIRE(got.has_value());
    }
}

// ---- The reader: all or nothing ---------------------------------------------------------------

TEST_CASE("GIF reading: every shorter file is refused or gives the very same picture", "[gif][robust]")
{
    GifFrame f;
    f.w = 12;
    f.h = 9;
    f.interlaced = true;
    f.indices = gifIndices(108, 4, 0, 2);
    f.gce = {0x01, 0x05, 0x00, 0x02};
    const Bytes full = gifHand(12, 9, gifRgbPalette(), {f});
    std::string error;
    const std::optional<RasterImage> want = gifDecoded(full, error);
    REQUIRE(want.has_value());
    for (std::size_t n = 0; n < full.size(); ++n)
    {
        const Bytes cut(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(n));
        const std::optional<RasterImage> got = gifDecoded(cut, error);
        INFO(n << " of " << full.size() << " bytes");
        if (got)
            REQUIRE(samePixels(*got, must(want))); // only the missing trailer can be spared
        else
            REQUIRE_FALSE(error.empty());
    }
    // Only the trailer may be missing: anything cut before the picture's end is refused.
    REQUIRE_FALSE(gifDecoded(Bytes(full.begin(), full.end() - 3), error).has_value());
}

TEST_CASE("GIF reading: corrupted files never crash and never give an invalid picture", "[gif][robust]")
{
    std::mt19937 rng(4242);
    GifFrame f;
    f.w = 20;
    f.h = 15;
    f.indices = gifIndices(300, 4, 0, 6);
    f.gce = {0x01, 0x05, 0x00, 0x02};
    for (bool interlaced : {false, true})
    {
        f.interlaced = interlaced;
        const Bytes good = gifHand(20, 15, gifRgbPalette(), {f});
        for (int round = 0; round < 3000; ++round)
        {
            Bytes b = good;
            for (int i = 0, hits = 1 + static_cast<int>(rng() % 4); i < hits; ++i)
                b[rng() % (round % 3 == 0 ? 40 : b.size())] = static_cast<std::uint8_t>(rng() & 0xFF); // often in the headers
            std::string error;
            const std::optional<RasterImage> got = gifDecoded(b, error);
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

TEST_CASE("GIF reading: hostile files are refused with a reason before anything big is made", "[gif][robust]")
{
    GifFrame f;
    f.w = 2;
    f.h = 2;
    f.indices = {0, 1, 2, 3};
    const Bytes good = gifHand(2, 2, gifRgbPalette(), {f});
    auto with = [&good](auto edit)
    {
        Bytes b = good;
        edit(b);
        return b;
    };
    REQUIRE(gifError(Bytes{}).find("Not a GIF") != std::string::npos);
    REQUIRE(gifError(Bytes{'G', 'I', 'F'}).find("Not a GIF") != std::string::npos);
    REQUIRE(gifError(with([](Bytes& b) { b[4] = '5'; })).find("Not a GIF") != std::string::npos);
    REQUIRE(gifError(Bytes(good.begin(), good.begin() + 8)).find("cut off") != std::string::npos);
    // No picture before the end, or a block that is nothing.
    REQUIRE(gifError(with([](Bytes& b) { b[13 + 12] = 0x3B; })).find("no picture") != std::string::npos);
    REQUIRE_FALSE(gifError(with([](Bytes& b) { b[13 + 12] = 0x55; })).empty());
    // No colour table anywhere.
    REQUIRE(gifError(gifHand(2, 2, {}, {f})).find("color table") != std::string::npos);
    // A frame of no size, one of size 65535 x 65535, and a screen of that size.
    GifFrame empty = f;
    empty.w = 0;
    empty.indices.clear();
    REQUIRE(gifError(gifHand(2, 2, gifRgbPalette(), {empty})).find("no size") != std::string::npos);
    GifFrame huge = f;
    huge.w = 65535;
    huge.h = 65535;
    huge.indices.clear();
    REQUIRE(gifError(gifHand(65535, 65535, gifRgbPalette(), {huge})).find("too big") != std::string::npos);
    // A frame that claims 8192 x 8192 and brings 4 pixels' worth of data: refused as cut off, not made.
    Bytes lie = gifHand(8192, 8192, gifRgbPalette(), {f});
    setLe16(lie, 6 + 7 + 12 + 1 + 4, 8192); // the frame's width
    setLe16(lie, 6 + 7 + 12 + 1 + 6, 8192); // and height
    REQUIRE(gifError(lie).find("cut off") != std::string::npos);
    // Code sizes that make no sense.
    for (int bad : {0, 1, 9, 12, 255})
        REQUIRE_FALSE(gifError(with([bad](Bytes& b) { b[13 + 12 + 10] = static_cast<std::uint8_t>(bad); })).empty());
    // A colour number past the palette (2 entries here, a pixel of 3).
    GifFrame onlyTwo = f;
    onlyTwo.indices = {0, 1, 3, 1}; // index 3 with a local table of 2 entries
    onlyTwo.localPalette = {1, 2, 3, 4, 5, 6};
    onlyTwo.minCode = 2;
    REQUIRE(gifError(gifHand(2, 2, {}, {onlyTwo})).find("palette") != std::string::npos);
}

// ---- The codec that routes to it ----------------------------------------------------------------

TEST_CASE("BuiltinFormatsCodec: a GIF is its own, and it writes the Gif format", "[gif][codec]")
{
    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    const RasterImage img = bmpMade(20, 10, [](int x, int y) { return bmp::Rgb{static_cast<std::uint8_t>(x * 12), static_cast<std::uint8_t>(y * 25), 99}; });
    Bytes out;
    std::string error;
    REQUIRE(codec.encode(img, ImageFormat::Gif, 90, out, error));
    REQUIRE(std::string(out.begin(), out.begin() + 6) == "GIF89a");
    REQUIRE(base.lastQuality == 0);
    const std::optional<RasterImage> got = codec.decode(out, error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img)); // 200 colours: exact
    REQUIRE_FALSE(isBmp(ImageFormat::Gif));

    Bytes none{7};
    REQUIRE_FALSE(codec.encode(RasterImage{}, ImageFormat::Gif, 90, none, error));
    REQUIRE(none == Bytes{7});
    // A BMP still goes to the BMP reader, anything else to the platform codec.
    Bytes bmpBytes;
    REQUIRE(codec.encode(img, ImageFormat::Bmp24, 90, bmpBytes, error));
    REQUIRE(codec.decode(bmpBytes, error).has_value());
    REQUIRE_FALSE(codec.decode(Bytes{'G', 'I', 'F', '8', '9', 'x', 0, 0, 0, 0}, error).has_value()); // not a GIF header: the fake rejects it
    REQUIRE(error == "not a fake picture");
}

TEST_CASE("imagefile: .gif names save a GIF; a saved GIF opens again; transparent pixels open as white", "[gif][imagefile]")
{
    REQUIRE(imagefile::formatForPath("a.gif") == ImageFormat::Gif);
    REQUIRE(imagefile::formatForPath("/x/PICTURE.GIF") == ImageFormat::Gif);
    REQUIRE(imagefile::formatForPath("a.gif.png") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("gif") == ImageFormat::Png);

    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    Bitmap b(9, 5, Rgba8{255, 255, 255, 255});
    b.at(0, 0) = Rgba8{1, 2, 3, 255};
    b.at(8, 4) = Rgba8{200, 100, 50, 255};
    const std::string path = tempPath("paint_test_gif_roundtrip.gif");
    std::string error;
    REQUIRE(imagefile::save(b, path, codec, error));
    std::optional<Bitmap> got = imagefile::open(path, codec, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).at(0, 0) == (Rgba8{1, 2, 3, 255}));
    REQUIRE(must(got).at(8, 4) == (Rgba8{200, 100, 50, 255}));
    REQUIRE(must(got).at(4, 2) == (Rgba8{255, 255, 255, 255}));

    GifFrame f;
    f.w = 3;
    f.h = 1;
    f.indices = {0, 1, 0};
    f.gce = {0x01, 0x00, 0x00, 0x01};
    const Bytes withHole = gifHand(3, 1, gifRgbPalette(), {f});
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(withHole.data()), static_cast<std::streamsize>(withHole.size()));
    got = imagefile::open(path, codec, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).at(1, 0) == kPageColor); // the transparent pixel is the white page
    REQUIRE(must(got).at(0, 0) == (Rgba8{255, 0, 0, 255}));

    // A cut file: refused, with the reason, nothing opened.
    Bytes cut = gifEncoded(bmpNoise(30, 30, 3));
    cut.resize(cut.size() / 2);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(cut.data()), static_cast<std::streamsize>(cut.size()));
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE_FALSE(error.empty());
    std::filesystem::remove(path);
}
