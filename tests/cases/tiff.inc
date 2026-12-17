// TIFF: the writer, the reader and the routing codec (core/image/tiff_*.hpp). No liteui. Uses a few
// helpers of cases/bmp.inc (Bytes, bmpNoise, bmpMade, samePixels), which must come first.

namespace
{
// ---- Making TIFFs by hand ---------------------------------------------------------------------

struct TiffTag
{
    std::uint16_t tag = 0;
    std::uint16_t type = 3;                // 1 byte, 3 short, 4 long, 5 rational
    std::vector<std::uint32_t> values;
};

struct TiffSpec
{
    bool little = true;
    std::vector<TiffTag> tags;             // without the strip tags
    std::vector<Bytes> strips;             // the data of each strip, in file order
    bool reverseStripOrder = false;        // store the strips last to first (their offsets say where)
    std::uint32_t version = 42;
};

void tiffPut16(Bytes& b, bool little, std::uint32_t v)
{
    const std::uint8_t lo = static_cast<std::uint8_t>(v & 0xFF), hi = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    b.push_back(little ? lo : hi);
    b.push_back(little ? hi : lo);
}
void tiffPut32(Bytes& b, bool little, std::uint32_t v)
{
    if (little)
    {
        tiffPut16(b, true, v & 0xFFFF);
        tiffPut16(b, true, v >> 16);
    }
    else
    {
        tiffPut16(b, false, v >> 16);
        tiffPut16(b, false, v & 0xFFFF);
    }
}

std::size_t tiffValueSize(std::uint16_t type) { return type == 1 ? 1 : type == 3 ? 2 : type == 5 ? 8 : 4; }

Bytes tiffValues(const TiffTag& t, bool little)
{
    Bytes out;
    for (std::uint32_t v : t.values)
        switch (t.type)
        {
        case 1: out.push_back(static_cast<std::uint8_t>(v)); break;
        case 3: tiffPut16(out, little, v); break;
        default: tiffPut32(out, little, v); break;
        }
    return out;
}

// The file: header, the IFD (tags sorted, plus StripOffsets and StripByteCounts for the strips),
// the values that do not fit in an entry, then the strips.
Bytes tiffHand(const TiffSpec& spec)
{
    std::vector<TiffTag> tags = spec.tags;
    const std::size_t n = spec.strips.size();
    tags.push_back({273, 4, std::vector<std::uint32_t>(n, 0)}); // offsets: filled below
    {
        TiffTag counts{279, 4, {}};
        for (const Bytes& s : spec.strips)
            counts.values.push_back(static_cast<std::uint32_t>(s.size()));
        tags.push_back(counts);
    }
    std::sort(tags.begin(), tags.end(), [](const TiffTag& a, const TiffTag& b) { return a.tag < b.tag; });

    const std::size_t ifdAt = 8, ifdSize = 2 + tags.size() * 12 + 4;
    std::size_t extra = ifdAt + ifdSize;
    for (const TiffTag& t : tags)
        if (t.values.size() * tiffValueSize(t.type) > 4)
            extra += (t.values.size() * tiffValueSize(t.type) + 1) & ~std::size_t{1};
    // Where each strip goes.
    std::vector<std::uint32_t> at(n);
    std::size_t pos = extra;
    for (std::size_t k = 0; k < n; ++k)
    {
        const std::size_t s = spec.reverseStripOrder ? n - 1 - k : k;
        at[s] = static_cast<std::uint32_t>(pos);
        pos += spec.strips[s].size();
    }
    for (TiffTag& t : tags)
        if (t.tag == 273)
            t.values = at;

    Bytes b{static_cast<std::uint8_t>(spec.little ? 'I' : 'M'), static_cast<std::uint8_t>(spec.little ? 'I' : 'M')};
    tiffPut16(b, spec.little, spec.version);
    tiffPut32(b, spec.little, static_cast<std::uint32_t>(ifdAt));
    tiffPut16(b, spec.little, static_cast<std::uint32_t>(tags.size()));
    Bytes tail;
    std::size_t tailAt = ifdAt + ifdSize;
    for (const TiffTag& t : tags)
    {
        tiffPut16(b, spec.little, t.tag);
        tiffPut16(b, spec.little, t.type);
        tiffPut32(b, spec.little, static_cast<std::uint32_t>(t.values.size()));
        Bytes v = tiffValues(t, spec.little);
        if (v.size() <= 4)
        {
            v.resize(4, 0);
            b.insert(b.end(), v.begin(), v.end());
        }
        else
        {
            tiffPut32(b, spec.little, static_cast<std::uint32_t>(tailAt));
            if (v.size() % 2 != 0)
                v.push_back(0);
            tail.insert(tail.end(), v.begin(), v.end());
            tailAt += v.size();
        }
    }
    tiffPut32(b, spec.little, 0);
    b.insert(b.end(), tail.begin(), tail.end());
    for (std::size_t k = 0; k < n; ++k)
    {
        const std::size_t s = spec.reverseStripOrder ? n - 1 - k : k;
        b.insert(b.end(), spec.strips[s].begin(), spec.strips[s].end());
    }
    return b;
}

// The tags every picture needs; the caller adds or replaces the rest.
TiffSpec tiffSpec(int w, int h, unsigned photometric, unsigned bits, unsigned spp, bool little = true)
{
    TiffSpec s;
    s.little = little;
    s.tags = {{256, 4, {static_cast<std::uint32_t>(w)}},
              {257, 4, {static_cast<std::uint32_t>(h)}},
              {258, 3, std::vector<std::uint32_t>(spp, bits)},
              {259, 3, {1}},
              {262, 3, {photometric}},
              {277, 3, {spp}},
              {278, 4, {static_cast<std::uint32_t>(h)}}};
    return s;
}

void tiffSet(TiffSpec& s, std::uint16_t tag, std::uint16_t type, std::vector<std::uint32_t> values)
{
    for (TiffTag& t : s.tags)
        if (t.tag == tag)
        {
            t = {tag, type, std::move(values)};
            return;
        }
    s.tags.push_back({tag, type, std::move(values)});
}

std::optional<RasterImage> tiffDecoded(const Bytes& b, std::string& error) { return tiff::decode(b, error); }

std::string tiffError(const Bytes& b)
{
    std::string error;
    const std::optional<RasterImage> got = tiff::decode(b, error);
    REQUIRE_FALSE(got.has_value());
    REQUIRE_FALSE(error.empty());
    return error;
}

Bytes tiffEncoded(const RasterImage& img)
{
    Bytes out;
    std::string error;
    REQUIRE(tiff::encode(img, out, error));
    REQUIRE(error.empty());
    return out;
}

Bytes rgbRows(const RasterImage& img) // the picture as chunky RGB rows
{
    Bytes out;
    for (std::size_t i = 0; i < img.rgba.size(); i += 4)
        out.insert(out.end(), img.rgba.begin() + static_cast<std::ptrdiff_t>(i), img.rgba.begin() + static_cast<std::ptrdiff_t>(i) + 3);
    return out;
}

bool tiffHas(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
} // namespace

// ---- Writing ----------------------------------------------------------------------------------

TEST_CASE("TIFF writing: the bytes of a 2 x 2 picture", "[tiff]")
{
    const RasterImage img = bmpMade(2, 2, [](int x, int y) { return bmp::Rgb{static_cast<std::uint8_t>(10 + x), static_cast<std::uint8_t>(20 + y), static_cast<std::uint8_t>(30 + x + y)}; });
    const Bytes b = tiffEncoded(img);
    REQUIRE(b[0] == 'I');
    REQUIRE(b[1] == 'I');
    REQUIRE(bmp::le16(b, 2) == 42);
    REQUIRE(bmp::le32(b, 4) == 8); // the first IFD, right after the header
    REQUIRE(bmp::le16(b, 8) == 12);

    // 12 entries, in increasing tag order as the specification requires.
    const tiff::Reader r{b, true};
    std::vector<tiff::Entry> entries;
    REQUIRE(tiff::readIfd(r, 8, entries));
    REQUIRE(entries.size() == 12);
    for (std::size_t i = 1; i < entries.size(); ++i)
        REQUIRE(entries[i - 1].tag < entries[i].tag);
    std::vector<std::uint32_t> v;
    auto get = [&](std::uint16_t tag)
    {
        const tiff::Entry* e = tiff::find(entries, tag);
        REQUIRE(e != nullptr);
        REQUIRE(tiff::values(r, *e, v));
        return v;
    };
    REQUIRE(get(tiff::ImageWidth) == std::vector<std::uint32_t>{2});
    REQUIRE(get(tiff::ImageLength) == std::vector<std::uint32_t>{2});
    REQUIRE(get(tiff::BitsPerSample) == std::vector<std::uint32_t>{8, 8, 8});
    REQUIRE(get(tiff::Compression) == std::vector<std::uint32_t>{1});
    REQUIRE(get(tiff::Photometric) == std::vector<std::uint32_t>{2});
    REQUIRE(get(tiff::SamplesPerPixel) == std::vector<std::uint32_t>{3});
    REQUIRE(get(tiff::RowsPerStrip) == std::vector<std::uint32_t>{2});
    REQUIRE(get(tiff::StripByteCounts) == std::vector<std::uint32_t>{12});
    REQUIRE(get(tiff::ResolutionUnit) == std::vector<std::uint32_t>{2});
    const std::uint32_t dataAt = get(tiff::StripOffsets)[0];
    REQUIRE(dataAt % 2 == 0);
    REQUIRE(b.size() == dataAt + 12);
    // The pixels: top row first, R G B.
    REQUIRE(Bytes(b.begin() + dataAt, b.end()) == Bytes{10, 20, 30, 11, 20, 31, 10, 21, 31, 11, 21, 32});
}

TEST_CASE("TIFF writing: several strips whose tables add up to the picture", "[tiff]")
{
    const RasterImage img = bmpNoise(100, 300, 6); // 300 bytes a row: 218 rows to a strip
    const Bytes b = tiffEncoded(img);
    const tiff::Reader r{b, true};
    std::vector<tiff::Entry> entries;
    REQUIRE(tiff::readIfd(r, 8, entries));
    std::vector<std::uint32_t> rps, offsets, counts;
    REQUIRE(tiff::values(r, *tiff::find(entries, tiff::RowsPerStrip), rps));
    REQUIRE(tiff::values(r, *tiff::find(entries, tiff::StripOffsets), offsets));
    REQUIRE(tiff::values(r, *tiff::find(entries, tiff::StripByteCounts), counts));
    REQUIRE(rps[0] == 218);
    REQUIRE(offsets.size() == 2);
    REQUIRE(counts.size() == 2);
    REQUIRE(counts[0] == 218u * 300u);
    REQUIRE(counts[1] == (300u - 218u) * 300u);
    REQUIRE(offsets[1] == offsets[0] + counts[0]);
    REQUIRE(offsets[1] + counts[1] == b.size());

    // One row wider than a strip is: still one row a strip, never zero.
    const RasterImage wide = bmpNoise(30000, 2, 3);
    std::string error;
    const std::optional<RasterImage> got = tiffDecoded(tiffEncoded(wide), error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), wide));
}

TEST_CASE("TIFF writing: a round trip is exact, at every kind of size", "[tiff]")
{
    for (auto [w, h] : {std::pair{1, 1}, std::pair{2, 3}, std::pair{7, 5}, std::pair{100, 300}, std::pair{257, 255}, std::pair{1, 500}, std::pair{500, 1}})
    {
        const RasterImage img = bmpNoise(w, h, static_cast<unsigned>(w * 7 + h));
        std::string error;
        const std::optional<RasterImage> got = tiffDecoded(tiffEncoded(img), error);
        INFO(w << " x " << h << ": " << error);
        REQUIRE(got.has_value());
        REQUIRE(samePixels(must(got), img));
    }
}

TEST_CASE("TIFF writing lays transparent pixels over white; it is deterministic; it refuses an empty picture", "[tiff]")
{
    RasterImage img;
    img.width = 3;
    img.height = 1;
    img.rgba = {0, 0, 0, 0, /**/ 0, 0, 0, 128, /**/ 10, 20, 30, 255};
    std::string error;
    const std::optional<RasterImage> got = tiffDecoded(tiffEncoded(img), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 255, 255, 255, 127, 127, 127, 255, 10, 20, 30, 255});
    REQUIRE(tiffEncoded(bmpNoise(9, 9, 2)) == tiffEncoded(bmpNoise(9, 9, 2)));
    Bytes out{4, 5};
    REQUIRE_FALSE(tiff::encode(RasterImage{}, out, error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(out == Bytes{4, 5});
}

// ---- Reading what other programs write ------------------------------------------------------------

TEST_CASE("TIFF reading: RGB, 8 bits, in both byte orders, one strip or many", "[tiff]")
{
    const RasterImage img = bmpNoise(5, 7, 12);
    const Bytes rows = rgbRows(img);
    for (bool little : {true, false})
    {
        TiffSpec one = tiffSpec(5, 7, 2, 8, 3, little);
        one.strips = {rows};
        std::string error;
        std::optional<RasterImage> got = tiffDecoded(tiffHand(one), error);
        INFO((little ? "little" : "big") << " endian: " << error);
        REQUIRE(got.has_value());
        REQUIRE(samePixels(must(got), img));

        for (unsigned rps : {1u, 2u, 3u, 7u}) // rows to a strip: the last strip may be short
        {
            TiffSpec many = tiffSpec(5, 7, 2, 8, 3, little);
            tiffSet(many, 278, 4, {rps});
            for (unsigned y = 0; y < 7; y += rps)
                many.strips.emplace_back(rows.begin() + static_cast<std::ptrdiff_t>(y) * 15,
                                         rows.begin() + static_cast<std::ptrdiff_t>(std::min(7u, y + rps)) * 15);
            got = tiffDecoded(tiffHand(many), error);
            INFO("rows per strip " << rps << ": " << error);
            REQUIRE(got.has_value());
            REQUIRE(samePixels(must(got), img));
            many.reverseStripOrder = true; // the offsets, not the order in the file, say where the rows are
            got = tiffDecoded(tiffHand(many), error);
            REQUIRE(got.has_value());
            REQUIRE(samePixels(must(got), img));
        }
    }
}

TEST_CASE("TIFF reading: no RowsPerStrip means one strip; a strip may be longer than its rows", "[tiff]")
{
    const RasterImage img = bmpNoise(4, 3, 5);
    TiffSpec s = tiffSpec(4, 3, 2, 8, 3);
    s.tags.erase(std::remove_if(s.tags.begin(), s.tags.end(), [](const TiffTag& t) { return t.tag == 278; }), s.tags.end());
    Bytes padded = rgbRows(img);
    padded.insert(padded.end(), 20, 0xEE); // slack after the rows
    s.strips = {padded};
    std::string error;
    const std::optional<RasterImage> got = tiffDecoded(tiffHand(s), error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));
}

TEST_CASE("TIFF reading: 16 bits a sample keeps the high byte, in either byte order", "[tiff]")
{
    for (bool little : {true, false})
    {
        TiffSpec s = tiffSpec(2, 1, 2, 16, 3, little);
        Bytes px;
        for (std::uint32_t v : {0xFF00u, 0x8001u, 0x1234u, 0x0000u, 0xABCDu, 0xFFFFu})
            tiffPut16(px, little, v);
        s.strips = {px};
        std::string error;
        const std::optional<RasterImage> got = tiffDecoded(tiffHand(s), error);
        REQUIRE(got.has_value());
        REQUIRE(must(got).rgba == Bytes{0xFF, 0x80, 0x12, 255, 0x00, 0xAB, 0xFF, 255});
    }
}

TEST_CASE("TIFF reading: grey, black-is-zero and white-is-zero, at 1, 2, 4, 8 and 16 bits", "[tiff]")
{
    std::string error;
    // 8 bits.
    TiffSpec g8 = tiffSpec(3, 1, 1, 8, 1);
    g8.strips = {Bytes{0, 100, 255}};
    std::optional<RasterImage> got = tiffDecoded(tiffHand(g8), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{0, 0, 0, 255, 100, 100, 100, 255, 255, 255, 255, 255});
    TiffSpec w8 = tiffSpec(3, 1, 0, 8, 1); // white is zero
    w8.strips = {Bytes{0, 100, 255}};
    got = tiffDecoded(tiffHand(w8), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 255, 255, 255, 155, 155, 155, 255, 0, 0, 0, 255});
    // 1 bit, 10 pixels a row (two bytes): 1010101001 -> pixels 0,2,4,6 and 9 are white.
    TiffSpec g1 = tiffSpec(10, 1, 1, 1, 1);
    g1.strips = {Bytes{0b10101010, 0b01000000}};
    got = tiffDecoded(tiffHand(g1), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 255);
    REQUIRE(must(got).rgba[4] == 0);
    REQUIRE(must(got).rgba[std::size_t{8} * 4] == 0);
    REQUIRE(must(got).rgba[std::size_t{9} * 4] == 255);
    TiffSpec w1 = g1;
    w1.tags[4].values = {0}; // photometric 0: white is zero
    got = tiffDecoded(tiffHand(w1), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 0);
    REQUIRE(must(got).rgba[4] == 255);
    // 2 and 4 bits: the levels are stretched to 0..255.
    TiffSpec g2 = tiffSpec(4, 1, 1, 2, 1);
    g2.strips = {Bytes{0b00011011}};
    got = tiffDecoded(tiffHand(g2), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 0);
    REQUIRE(must(got).rgba[4] == 85);
    REQUIRE(must(got).rgba[8] == 170);
    REQUIRE(must(got).rgba[12] == 255);
    TiffSpec g4 = tiffSpec(3, 1, 1, 4, 1);
    g4.strips = {Bytes{0x0F, 0x80}};
    got = tiffDecoded(tiffHand(g4), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 0);
    REQUIRE(must(got).rgba[4] == 255);
    REQUIRE(must(got).rgba[8] == 136);
    // 16 bits.
    TiffSpec g16 = tiffSpec(2, 1, 1, 16, 1, false);
    g16.strips = {Bytes{0xAB, 0xCD, 0x00, 0xFF}};
    got = tiffDecoded(tiffHand(g16), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 0xAB);
    REQUIRE(must(got).rgba[4] == 0x00);
}

TEST_CASE("TIFF reading: palette pictures use the colour map, 16 bits a value", "[tiff]")
{
    // 2 bits: four colours; the map is all the reds, then all the greens, then all the blues.
    TiffSpec s = tiffSpec(4, 1, 3, 2, 1);
    tiffSet(s, 320, 3, {0xFF00, 0x0000, 0x8000, 0x1234, /**/ 0x0000, 0xFF00, 0x8000, 0x5678, /**/ 0x0000, 0x0000, 0xFF00, 0x9ABC});
    s.strips = {Bytes{0b00011011}};
    std::string error;
    const std::optional<RasterImage> got = tiffDecoded(tiffHand(s), error);
    INFO(error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{255, 0, 0, 255, 0, 255, 0, 255, 128, 128, 255, 255, 0x12, 0x56, 0x9A, 255});

    // 8 bits, a full map.
    TiffSpec p8 = tiffSpec(2, 1, 3, 8, 1);
    std::vector<std::uint32_t> map(768, 0);
    map[7] = 0x4400;
    map[256 + 7] = 0x5500;
    map[512 + 7] = 0x6600;
    tiffSet(p8, 320, 3, map);
    p8.strips = {Bytes{7, 0}};
    const std::optional<RasterImage> big = tiffDecoded(tiffHand(p8), error);
    REQUIRE(big.has_value());
    REQUIRE(must(big).rgba == Bytes{0x44, 0x55, 0x66, 255, 0, 0, 0, 255});
}

TEST_CASE("TIFF reading: an alpha channel, associated or not, comes out as straight alpha", "[tiff]")
{
    std::string error;
    TiffSpec un = tiffSpec(2, 1, 2, 8, 4);
    tiffSet(un, 338, 3, {2}); // unassociated alpha
    un.strips = {Bytes{10, 20, 30, 128, 40, 50, 60, 0}};
    std::optional<RasterImage> got = tiffDecoded(tiffHand(un), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{10, 20, 30, 128, 40, 50, 60, 0});

    TiffSpec as = tiffSpec(2, 1, 2, 8, 4);
    tiffSet(as, 338, 3, {1}); // associated: the colours were multiplied by the alpha
    as.strips = {Bytes{50, 100, 25, 128, 9, 9, 9, 0}};
    got = tiffDecoded(tiffHand(as), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba[0] == 100); // 50 / (128/255), rounded
    REQUIRE(must(got).rgba[1] == 199);
    REQUIRE(must(got).rgba[2] == 50);
    REQUIRE(must(got).rgba[3] == 128);
    REQUIRE(must(got).rgba[4] == 0); // alpha 0: no colour to recover
    REQUIRE(must(got).rgba[7] == 0);

    TiffSpec unspecified = tiffSpec(1, 1, 2, 8, 4);
    tiffSet(unspecified, 338, 3, {0}); // an extra sample that is not alpha: ignored
    unspecified.strips = {Bytes{1, 2, 3, 7}};
    got = tiffDecoded(tiffHand(unspecified), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{1, 2, 3, 255});

    TiffSpec ga = tiffSpec(2, 1, 1, 8, 2); // grey with alpha
    tiffSet(ga, 338, 3, {2});
    ga.strips = {Bytes{200, 255, 100, 10}};
    got = tiffDecoded(tiffHand(ga), error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).rgba == Bytes{200, 200, 200, 255, 100, 100, 100, 10});
}

TEST_CASE("TIFF reading: every orientation turns the picture the way the specification says", "[tiff]")
{
    // Stored 3 wide, 2 high: A B C / D E F. Each letter is a grey level.
    const Bytes stored{10, 20, 30, 40, 50, 60};
    struct Case { unsigned orientation; int w, h; Bytes grey; };
    const Case cases[] = {
        {1, 3, 2, {10, 20, 30, 40, 50, 60}}, // as stored
        {2, 3, 2, {30, 20, 10, 60, 50, 40}}, // flipped left to right
        {3, 3, 2, {60, 50, 40, 30, 20, 10}}, // turned half way
        {4, 3, 2, {40, 50, 60, 10, 20, 30}}, // flipped top to bottom
        {5, 2, 3, {10, 40, 20, 50, 30, 60}}, // transposed
        {6, 2, 3, {40, 10, 50, 20, 60, 30}}, // turned a quarter clockwise
        {7, 2, 3, {60, 30, 50, 20, 40, 10}}, // transposed and turned half way
        {8, 2, 3, {30, 60, 20, 50, 10, 40}}, // turned a quarter the other way
    };
    for (const Case& c : cases)
    {
        TiffSpec s = tiffSpec(3, 2, 1, 8, 1);
        tiffSet(s, 274, 3, {c.orientation});
        s.strips = {stored};
        std::string error;
        const std::optional<RasterImage> got = tiffDecoded(tiffHand(s), error);
        INFO("orientation " << c.orientation << ": " << error);
        REQUIRE(got.has_value());
        REQUIRE(must(got).width == c.w);
        REQUIRE(must(got).height == c.h);
        Bytes grey;
        for (std::size_t i = 0; i < must(got).rgba.size(); i += 4)
            grey.push_back(must(got).rgba[i]);
        REQUIRE(grey == c.grey);
    }
    TiffSpec odd = tiffSpec(3, 2, 1, 8, 1); // a value outside 1 to 8 is taken as 1
    tiffSet(odd, 274, 3, {9});
    odd.strips = {stored};
    std::string error;
    REQUIRE(tiffDecoded(tiffHand(odd), error).has_value());
    REQUIRE(must(tiffDecoded(tiffHand(odd), error)).width == 3);
}

// ---- All or nothing -----------------------------------------------------------------------------

TEST_CASE("TIFF reading: every shorter file is refused", "[tiff][robust]")
{
    for (const RasterImage& img : {bmpNoise(6, 5, 1), bmpNoise(100, 300, 2)}) // one strip, two strips
    {
        const Bytes full = tiffEncoded(img);
        for (std::size_t n = 0; n < full.size(); ++n)
        {
            const Bytes cut(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(n));
            std::string error;
            INFO(n << " of " << full.size() << " bytes");
            REQUIRE_FALSE(tiffDecoded(cut, error).has_value());
            REQUIRE_FALSE(error.empty());
        }
    }
}

TEST_CASE("TIFF reading: corrupted files never crash and never give an invalid picture", "[tiff][robust]")
{
    std::mt19937 rng(31337);
    const Bytes ours = tiffEncoded(bmpNoise(9, 7, 4));
    TiffSpec be = tiffSpec(9, 7, 2, 8, 3, false);
    be.strips = {rgbRows(bmpNoise(9, 7, 4))};
    const Bytes theirs = tiffHand(be);
    for (const Bytes& good : {ours, theirs})
        for (int round = 0; round < 3000; ++round)
        {
            Bytes b = good;
            for (int i = 0, hits = 1 + static_cast<int>(rng() % 4); i < hits; ++i)
                b[rng() % (round % 3 == 0 ? 200 : b.size())] = static_cast<std::uint8_t>(rng() & 0xFF); // often in the IFD
            std::string error;
            const std::optional<RasterImage> got = tiffDecoded(b, error);
            if (got)
            {
                REQUIRE(must(got).valid());
                REQUIRE(static_cast<std::int64_t>(must(got).width) * must(got).height <= bmp::kMaxPixels);
            }
            else
                REQUIRE_FALSE(error.empty());
        }
}

TEST_CASE("TIFF reading: what is not supported is refused, saying so", "[tiff][robust]")
{
    const Bytes px = rgbRows(bmpNoise(4, 4, 1));
    auto rgb = [&](auto edit)
    {
        TiffSpec s = tiffSpec(4, 4, 2, 8, 3);
        s.strips = {px};
        edit(s);
        return tiffHand(s);
    };
    for (std::uint32_t c : {2u, 3u, 4u, 5u, 7u, 8u, 32773u})
        REQUIRE(tiffHas(tiffError(rgb([c](TiffSpec& s) { tiffSet(s, 259, 3, {c}); })), "ompress"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 322, 4, {16}); })), "Tiled"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 284, 3, {2}); })), "separate"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 266, 3, {2}); })), "bit order"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 339, 3, {3}); })), "floating"));
    for (std::uint32_t p : {4u, 5u, 6u, 8u, 9u, 32844u})
        REQUIRE(tiffHas(tiffError(rgb([p](TiffSpec& s) { tiffSet(s, 262, 3, {p}); })), "color model"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { s.version = 43; })), "BigTIFF"));
    for (std::uint32_t bits : {2u, 4u, 12u, 32u, 0u})
        REQUIRE_FALSE(tiffError(rgb([bits](TiffSpec& s) { tiffSet(s, 258, 3, {bits, bits, bits}); })).empty());
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 258, 3, {8, 8, 16}); })), "different sizes"));
    for (std::uint32_t spp : {0u, 1u, 2u, 5u})
        REQUIRE_FALSE(tiffError(rgb([spp](TiffSpec& s) { tiffSet(s, 277, 3, {spp}); })).empty());
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { s.tags.erase(s.tags.begin() + 4); })), "color model")); // no photometric
}

TEST_CASE("TIFF reading: sizes and strips that cannot be right are refused before anything is made", "[tiff][robust]")
{
    const Bytes px = rgbRows(bmpNoise(4, 4, 1));
    auto rgb = [&](auto edit)
    {
        TiffSpec s = tiffSpec(4, 4, 2, 8, 3);
        s.strips = {px};
        edit(s);
        return tiffHand(s);
    };
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 256, 4, {0}); })), "no size"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 257, 4, {0}); })), "no size"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 256, 4, {0xFFFFFFFFu}); tiffSet(s, 257, 4, {0xFFFFFFFFu}); })), "too big"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 256, 4, {8192}); tiffSet(s, 257, 4, {8193}); })), "too big"));
    // 8192 x 8192 is allowed, but 4 x 4 pixels of data are not enough for it.
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 256, 4, {8192}); tiffSet(s, 257, 4, {8192}); tiffSet(s, 278, 4, {8192}); })), "cut off"));
    // One pixel wide and 67 million high claims 67 million strips of data: refused, nothing made.
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 256, 4, {1}); tiffSet(s, 257, 4, {1u << 26}); tiffSet(s, 278, 4, {1}); })), "cut off"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { tiffSet(s, 278, 4, {0}); })), "not valid"));
    // Strips: fewer counts than rows need, a strip that runs off the file, a count that is too small.
    TiffSpec two = tiffSpec(4, 4, 2, 8, 3);
    tiffSet(two, 278, 4, {2});
    two.strips = {Bytes(px.begin(), px.begin() + 24)}; // one strip for two
    REQUIRE(tiffHas(tiffError(tiffHand(two)), "cut off"));
    TiffSpec shortCount = tiffSpec(4, 4, 2, 8, 3);
    shortCount.strips = {Bytes(px.begin(), px.end() - 1)}; // one byte too few
    REQUIRE(tiffHas(tiffError(tiffHand(shortCount)), "cut off"));
    Bytes pastEnd = rgb([](TiffSpec&) {});
    pastEnd.resize(pastEnd.size() - 5);
    REQUIRE(tiffHas(tiffError(pastEnd), "cut off"));
    REQUIRE(tiffHas(tiffError(rgb([](TiffSpec& s) { s.tags.push_back({273, 4, {1000000}}); s.tags.pop_back(); s.strips.clear(); })), "picture data"));
    // The colour map of a palette picture: missing, or the wrong length.
    TiffSpec pal = tiffSpec(2, 1, 3, 4, 1);
    pal.strips = {Bytes{0x01}};
    REQUIRE(tiffHas(tiffError(tiffHand(pal)), "color map"));
    tiffSet(pal, 320, 3, std::vector<std::uint32_t>(10, 0));
    REQUIRE(tiffHas(tiffError(tiffHand(pal)), "color map"));
    // Not a TIFF at all, or only its first bytes.
    REQUIRE(tiffHas(tiffError(Bytes{}), "Not a TIFF"));
    REQUIRE(tiffHas(tiffError(Bytes{'P', 'N', 'G', 0}), "Not a TIFF"));
    REQUIRE(tiffHas(tiffError(Bytes{'I', 'I', 42, 0}), "cut off"));
    REQUIRE(tiffHas(tiffError(Bytes{'I', 'I', 42, 0, 0xFF, 0xFF, 0xFF, 0x7F}), "cut off")); // the IFD is nowhere
}

TEST_CASE("TIFF reading: the directory is checked against the file", "[tiff][robust]")
{
    const Bytes good = tiffEncoded(bmpNoise(4, 4, 1));
    // More entries than the file holds.
    Bytes b = good;
    b[8] = 0xFF;
    b[9] = 0xFF;
    REQUIRE(tiffHas(tiffError(b), "cut off"));
    // The values of one entry point outside the file: the entry is ignored, and the rest decides.
    b = good;
    const tiff::Reader r{good, true};
    std::vector<tiff::Entry> entries;
    REQUIRE(tiff::readIfd(r, 8, entries));
    const std::size_t bitsEntry = 8 + 2 + 2 * 12; // the third entry: BitsPerSample, whose values are an offset
    REQUIRE(bmp::le16(good, bitsEntry) == tiff::BitsPerSample);
    for (std::size_t i = 0; i < 4; ++i)
        b[bitsEntry + 8 + i] = 0xFF;
    REQUIRE_FALSE(tiffError(b).empty()); // no bits a sample: the default of 1 does not suit RGB
}

// ---- The codec that routes to it ----------------------------------------------------------------

TEST_CASE("BuiltinFormatsCodec: a TIFF is its own, and it writes the Tiff format", "[tiff][codec]")
{
    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    const RasterImage img = bmpNoise(21, 13, 9);
    Bytes out;
    std::string error;
    REQUIRE(codec.encode(img, ImageFormat::Tiff, 90, out, error));
    REQUIRE(out[0] == 'I');
    REQUIRE(out[1] == 'I');
    REQUIRE(base.lastQuality == 0);
    const std::optional<RasterImage> got = codec.decode(out, error);
    REQUIRE(got.has_value());
    REQUIRE(samePixels(must(got), img));
    // Big-endian files are found too, and BigTIFF is named, not mistaken for something else.
    TiffSpec be = tiffSpec(2, 1, 2, 8, 3, false);
    be.strips = {Bytes{1, 2, 3, 4, 5, 6}};
    REQUIRE(codec.decode(tiffHand(be), error).has_value());
    TiffSpec bigTiff = be;
    bigTiff.version = 43;
    REQUIRE_FALSE(codec.decode(tiffHand(bigTiff), error).has_value());
    REQUIRE(tiffHas(error, "BigTIFF"));
    Bytes none{3};
    REQUIRE_FALSE(codec.encode(RasterImage{}, ImageFormat::Tiff, 90, none, error));
    REQUIRE(none == Bytes{3});
}

TEST_CASE("imagefile: .tif and .tiff names save a TIFF; it opens again; a cut file is refused", "[tiff][imagefile]")
{
    REQUIRE(imagefile::formatForPath("a.tif") == ImageFormat::Tiff);
    REQUIRE(imagefile::formatForPath("/x/PICTURE.TIFF") == ImageFormat::Tiff);
    REQUIRE(imagefile::formatForPath("a.Tif") == ImageFormat::Tiff);
    REQUIRE(imagefile::formatForPath("a.tif.png") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("tiff") == ImageFormat::Png);

    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    Bitmap b(13, 6, Rgba8{255, 255, 255, 255});
    b.at(0, 0) = Rgba8{1, 2, 3, 255};
    b.at(12, 5) = Rgba8{200, 100, 50, 255};
    const std::string path = tempPath("paint_test_tiff_roundtrip.tif");
    std::string error;
    REQUIRE(imagefile::save(b, path, codec, error));
    std::optional<Bitmap> got = imagefile::open(path, codec, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).at(0, 0) == (Rgba8{1, 2, 3, 255}));
    REQUIRE(must(got).at(12, 5) == (Rgba8{200, 100, 50, 255}));
    REQUIRE(must(got).at(6, 3) == (Rgba8{255, 255, 255, 255}));

    // A TIFF with an alpha channel opens painted over the white page.
    TiffSpec s = tiffSpec(2, 1, 2, 8, 4);
    tiffSet(s, 338, 3, {2});
    s.strips = {Bytes{10, 20, 30, 255, 0, 0, 0, 0}};
    const Bytes withAlpha = tiffHand(s);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(withAlpha.data()), static_cast<std::streamsize>(withAlpha.size()));
    got = imagefile::open(path, codec, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).at(0, 0) == (Rgba8{10, 20, 30, 255}));
    REQUIRE(must(got).at(1, 0) == kPageColor);

    Bytes cut = tiffEncoded(bmpNoise(30, 30, 3));
    cut.resize(cut.size() - 7);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(cut.data()), static_cast<std::streamsize>(cut.size()));
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE(tiffHas(error, "cut off"));
    std::filesystem::remove(path);
}
