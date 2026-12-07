// The .litepaint reader against damaged, hostile and unusual input, and the
// writer and reader against other locales. The promise under test:
//   * a file is either refused, with the drawing left exactly as it was, or it is
//     read into a drawing that is sound (finite numbers, valid sizes and modes)
//     and that writes and reads back unchanged;
//   * a file that stops short anywhere is refused;
//   * what is written can always be read back, on any machine.

namespace
{
struct RbCommaDecimal : std::numpunct<char>
{
    char do_decimal_point() const override { return ','; }
};
struct RbGrouping : std::numpunct<char>
{
    char do_thousands_sep() const override { return '.'; }
    std::string do_grouping() const override { return "\3"; }
};

// The same version of the same small picture, as each version of the format
// wrote it: two strokes of two and one points.
const std::string kRbV1 = "LITEPAINT1\n2\n1 2 3 255 4 2\n1.5 2\n3 4.25\n10 20 30 128 6.5 1\n7 8\n";
const std::string kRbV2 = "LITEPAINT2\n640 480\n2\n1 2 3 255 4 2\n1.5 2\n3 4.25\n10 20 30 128 6.5 1\n7 8\n";

Drawing rbPicture()
{
    Drawing d;
    d.setSize(640, 480);
    d.addStroke(Stroke{{Point{1.5f, 2.0f}, Point{3.0f, 4.25f}}, Rgba8{1, 2, 3, 255}, 4.0f, StrokeMode::Normal});
    d.addStroke(Stroke{{Point{-0.0f, 1e-7f}, Point{3.4e10f, 0.1f}, Point{7.0f, 8.0f}}, kPageColor, 12.5f, StrokeMode::Erase});
    d.addStroke(Stroke{{Point{9.0f, 9.0f}}, Rgba8{10, 20, 30, 128}, 0.7f, StrokeMode::Normal});
    return d;
}

std::string rbWrite(const Drawing& d)
{
    std::ostringstream out;
    litepaint::write(out, d);
    return out.str();
}

const std::string kRbV3 = rbWrite(rbPicture());

uint32_t rbBits(float f) { return std::bit_cast<uint32_t>(f); }

// Bit for bit the same drawing: page, strokes, modes, colors, widths, points.
bool rbSame(const Drawing& a, const Drawing& b)
{
    if (a.width() != b.width() || a.height() != b.height() || a.strokes().size() != b.strokes().size())
        return false;
    for (size_t i = 0; i < a.strokes().size(); ++i)
    {
        const Stroke& x = a.strokes()[i];
        const Stroke& y = b.strokes()[i];
        if (x.mode != y.mode || !(x.color == y.color) || rbBits(x.width) != rbBits(y.width) || x.pts.size() != y.pts.size())
            return false;
        for (size_t j = 0; j < x.pts.size(); ++j)
            if (rbBits(x.pts[j].x) != rbBits(y.pts[j].x) || rbBits(x.pts[j].y) != rbBits(y.pts[j].y))
                return false;
    }
    return true;
}

// What every drawing that was read from a file must satisfy, and that it
// survives being written and read again.
bool rbSound(const Drawing& d)
{
    if (d.width() < kMinPageSize || d.width() > kMaxPageSize || d.height() < kMinPageSize || d.height() > kMaxPageSize)
        return false;
    for (const Stroke& s : d.strokes())
    {
        if (s.mode != StrokeMode::Normal && s.mode != StrokeMode::Erase)
            return false;
        if (!std::isfinite(s.width))
            return false;
        for (const Point& p : s.pts)
            if (!std::isfinite(p.x) || !std::isfinite(p.y))
                return false;
    }
    std::istringstream again(rbWrite(d));
    Drawing e;
    return litepaint::read(again, e) && rbSame(d, e) && rbWrite(e) == rbWrite(d);
}

bool rbRead(const std::string& text, Drawing& d)
{
    std::istringstream in(text);
    return litepaint::read(in, d);
}

// Reads `text` into a picture that is already open. Refused: it must be exactly
// as it was. Accepted: the result must be sound. Returns whether it was accepted.
bool rbReadChecked(const std::string& text)
{
    Drawing d = rbPicture();
    const Drawing before = rbPicture();
    const unsigned rev = d.revision();
    if (!rbRead(text, d))
    {
        REQUIRE(rbSame(d, before));
        REQUIRE(d.revision() == rev);
        return false;
    }
    REQUIRE(rbSound(d));
    return true;
}

// The tokens of a text, with where each starts and how long it is.
std::vector<std::pair<size_t, size_t>> rbTokenSpans(const std::string& text)
{
    std::vector<std::pair<size_t, size_t>> spans;
    size_t i = 0;
    while (i < text.size())
    {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i])))
            ++i;
        const size_t start = i;
        while (i < text.size() && !std::isspace(static_cast<unsigned char>(text[i])))
            ++i;
        if (i > start)
            spans.emplace_back(start, i - start);
    }
    return spans;
}
} // namespace

// ---- versions ----

TEST_CASE("litepaint reads each version it ever wrote", "[io][robust]")
{
    for (const std::string& text : {kRbV1, kRbV2})
    {
        Drawing d;
        REQUIRE(rbRead(text, d));
        REQUIRE(d.strokes().size() == 2);
        REQUIRE(d.strokes()[0].pts.size() == 2);
        REQUIRE(d.strokes()[0].pts[1].y == 4.25f);
        REQUIRE(d.strokes()[1].color == Rgba8{10, 20, 30, 128});
        REQUIRE(d.strokes()[1].width == 6.5f);
        REQUIRE(d.strokes()[0].mode == StrokeMode::Normal);
        REQUIRE(d.strokes()[1].mode == StrokeMode::Normal);
    }
    Drawing v1, v2;
    REQUIRE(rbRead(kRbV1, v1));
    REQUIRE(rbRead(kRbV2, v2));
    REQUIRE(v1.width() == static_cast<int>(kPageW)); // version 1 has no size: the default page
    REQUIRE(v1.height() == static_cast<int>(kPageH));
    REQUIRE(v2.width() == 640);
    REQUIRE(v2.height() == 480);

    Drawing v3;
    REQUIRE(rbRead(kRbV3, v3));
    REQUIRE(rbSame(v3, rbPicture()));
    REQUIRE(kRbV3.rfind("LITEPAINT3\n", 0) == 0);
}

TEST_CASE("litepaint: what each version has is fixed for good", "[io][robust]")
{
    using litepaint::detail::featuresOf;
    REQUIRE(litepaint::kOldestVersion == 1);
    REQUIRE(litepaint::kCurrentVersion == 3);
    REQUIRE_FALSE(featuresOf(1).pageSize);
    REQUIRE_FALSE(featuresOf(1).strokeMode);
    REQUIRE(featuresOf(2).pageSize);
    REQUIRE_FALSE(featuresOf(2).strokeMode);
    REQUIRE(featuresOf(3).pageSize);
    REQUIRE(featuresOf(3).strokeMode);
    // A later version only adds: nothing a version had is lost.
    for (int v = 1; v < 10; ++v)
    {
        REQUIRE(featuresOf(v + 1).pageSize >= featuresOf(v).pageSize);
        REQUIRE(featuresOf(v + 1).strokeMode >= featuresOf(v).strokeMode);
    }
}

TEST_CASE("litepaint refuses a magic word that is not exactly a known version", "[io][robust]")
{
    const std::string body = "\n640 480\n0\n";
    for (const char* magic : {"LITEPAINT0", "LITEPAINT4", "LITEPAINT9", "LITEPAINT10", "LITEPAINT03", "LITEPAINT3x",
                              "LITEPAINT+3", "LITEPAINT-3", "LITEPAINT3.0", "LITEPAINT", "litepaint3", "LitePaint3",
                              "LITEPAINT 3", "LITEPAINT99999999999999999999", "XLITEPAINT3", "3", ""})
        REQUIRE_FALSE(rbReadChecked(magic + body));
    REQUIRE(rbReadChecked("LITEPAINT3" + body));
    REQUIRE(rbReadChecked("LITEPAINT2" + body));
}

// ---- a file that stops short ----

TEST_CASE("litepaint refuses a file cut off anywhere, in every version", "[io][robust]")
{
    for (const std::string& full : {kRbV1, kRbV2, kRbV3})
    {
        REQUIRE(rbReadChecked(full)); // the whole file is fine
        for (size_t cut = 0; cut < full.size(); ++cut)
        {
            INFO("cut after " << cut << " of " << full.size() << " bytes of " << full.substr(0, 10));
            REQUIRE_FALSE(rbReadChecked(full.substr(0, cut)));
        }
    }
}

TEST_CASE("litepaint refuses a file cut inside its last number even when that is still a number", "[io][robust]")
{
    // "...\n7 8\n" cut to "...\n7 8" and "...\n7 " both stop short; so does "4.25" cut to "4.2".
    REQUIRE_FALSE(rbReadChecked(kRbV2.substr(0, kRbV2.size() - 1)));
    REQUIRE(rbReadChecked(kRbV2));
    REQUIRE(rbReadChecked(kRbV2 + "\n")); // more whitespace is fine
    REQUIRE(rbReadChecked("LITEPAINT2\n640 480\n0\n"));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT2\n640 480\n0")); // the count itself may be cut ("10" to "1")
}

TEST_CASE("litepaint refuses anything but blank space after the last stroke", "[io][robust]")
{
    // A count that is too small, or a word that went missing, leaves the rest of
    // the strokes "after the last one": that must not open as a smaller picture.
    REQUIRE_FALSE(rbReadChecked(kRbV3 + "extra section\n1 2 3\n"));
    REQUIRE_FALSE(rbReadChecked(kRbV3 + "\xFF\xFE binary junk \x01\x02\n"));
    REQUIRE_FALSE(rbReadChecked(kRbV3 + "0"));
    REQUIRE_FALSE(rbReadChecked(kRbV3 + std::string(1, '\0')));
    REQUIRE_FALSE(rbReadChecked(kRbV3 + std::string(5'000'000, '1')));
    REQUIRE(rbReadChecked(kRbV3 + "\n\n  \t \r\n"));

    // The same picture with its count one too small: the last stroke is left over.
    std::string small = kRbV3;
    small.replace(small.find("\n3\n"), 3, "\n2\n");
    REQUIRE_FALSE(rbReadChecked(small));
    // ...and with its count too large it runs out of file.
    std::string large = kRbV3;
    large.replace(large.find("\n3\n"), 3, "\n4\n");
    REQUIRE_FALSE(rbReadChecked(large));
}

TEST_CASE("litepaint refuses a file with its count or page line missing", "[io][robust]")
{
    // With the count gone the next word, the first stroke's mode 0, becomes the
    // count: an empty picture followed by data. That is the old silent data loss.
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n640 480\n0 1 2 3 255 4 1\n5 5\n"));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n0 1 2 3 255 4 1\n5 5\n"));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT2\n640 480\n\n1 2 3 255 4 1\n5 5\n"));
}

// ---- strictness ----

TEST_CASE("litepaint refuses a stroke count that is not a plain unsigned integer", "[io][robust]")
{
    // The old reader took "0x1" as 0 strokes and went on: a damaged file opened
    // as an empty picture, and saving it would have replaced the original.
    for (const char* count : {"-1", "-0", "+1", "0x1", "1.0", "1e0", "", "abc", "1abc", "18446744073709551616",
                              "18446744073709551615", "4294967296"})
        REQUIRE_FALSE(rbReadChecked(std::string("LITEPAINT3\n640 480\n") + count + "\n0 1 2 3 255 4 1\n5 5\n"));
}

TEST_CASE("litepaint refuses a page size that is not a plain whole number in range", "[io][robust]")
{
    for (const char* size : {"0 100", "100 0", "-1 100", "8193 100", "100 8193", "100.5 100", "1e2 100", "+100 100",
                             "0x64 100", "100", "abc 100", "99999999999 100", "100 99999999999"})
        REQUIRE_FALSE(rbReadChecked(std::string("LITEPAINT3\n") + size + "\n0\n"));
    REQUIRE(rbReadChecked("LITEPAINT3\n1 1\n0\n"));
    REQUIRE(rbReadChecked("LITEPAINT3\n8192 8192\n0\n"));
}

TEST_CASE("litepaint refuses colors, modes and counts that are not plain integers", "[io][robust]")
{
    const auto stroke = [](const std::string& mode, const std::string& r, const std::string& count) {
        return "LITEPAINT3\n100 100\n1\n" + mode + " " + r + " 2 3 255 4 " + count + "\n5 5\n";
    };
    REQUIRE(rbReadChecked(stroke("0", "1", "1")));
    for (const char* bad : {"1.0", "+1", "0x1", "1e0", "", "x", "99999999999"})
    {
        INFO("token " << bad);
        REQUIRE_FALSE(rbReadChecked(stroke(bad, "1", "1")));
        REQUIRE_FALSE(rbReadChecked(stroke("0", bad, "1")));
        REQUIRE_FALSE(rbReadChecked(stroke("0", "1", bad)));
    }
}

TEST_CASE("litepaint refuses numbers that are not finite, or that no float can hold", "[io][robust]")
{
    const auto withX = [](const std::string& x) { return "LITEPAINT3\n100 100\n1\n0 1 2 3 255 4 1\n" + x + " 5\n"; };
    REQUIRE(rbReadChecked(withX("1.5")));
    REQUIRE(rbReadChecked(withX("-0")));
    REQUIRE(rbReadChecked(withX("1e-40")));    // a denormal is a number
    REQUIRE(rbReadChecked(withX("3.4e38")));
    for (const char* bad : {"nan", "NaN", "inf", "-inf", "infinity", "1e999", "-1e999", "3.5e38", "1,5", "0x1p3", "+1.5", "1.5f", "--1"})
    {
        INFO("token " << bad);
        REQUIRE_FALSE(rbReadChecked(withX(bad)));
        REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n1\n0 1 2 3 255 " + std::string(bad) + " 1\n5 5\n")); // as the width
    }
}

TEST_CASE("litepaint clamps colors that are out of range but refuses nothing else about them", "[io][robust]")
{
    Drawing d;
    REQUIRE(rbRead("LITEPAINT3\n100 100\n1\n0 -5 300 128 1000 4 1\n5 5\n", d));
    REQUIRE(d.strokes()[0].color == Rgba8{0, 255, 128, 255});
}

// ---- hostile sizes ----

TEST_CASE("litepaint refuses counts far larger than the file, without trying to hold them", "[io][robust]")
{
    // None of these may allocate for the count they claim: they must simply run out of file.
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n18446744073709551615\n"));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n4294967296\n0 1 2 3 255 4 1\n1 1\n"));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n1\n0 1 2 3 255 4 18446744073709551615\n1 1\n"));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n1\n0 1 2 3 255 4 1000000000000\n1 1\n"));
    std::string many = "LITEPAINT3\n100 100\n5000\n"; // many strokes that each claim many points
    for (int i = 0; i < 5000; ++i)
        many += "0 1 2 3 255 4 65536\n1 1\n";
    REQUIRE_FALSE(rbReadChecked(many));
}

TEST_CASE("litepaint refuses one endless word", "[io][robust]")
{
    REQUIRE_FALSE(rbReadChecked(std::string(5'000'000, '1')));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n" + std::string(5'000'000, '1')));
    REQUIRE_FALSE(rbReadChecked("LITEPAINT3\n100 100\n1\n0 1 2 3 255 4 1\n" + std::string(5'000'000, '1') + " 5\n"));
}

TEST_CASE("litepaint reads a large drawing", "[io][robust]")
{
    Drawing big;
    std::vector<Point> pts;
    for (int i = 0; i < 200'000; ++i)
        pts.push_back(Point{static_cast<float>(i) * 0.37f, static_cast<float>(i % 977) / 3.0f});
    big.addStroke(Stroke{pts, Rgba8{1, 2, 3, 255}, 3.0f, StrokeMode::Normal});
    for (int i = 0; i < 2000; ++i)
        big.addStroke(Stroke{{Point{static_cast<float>(i), 1.0f}}, Rgba8{}, 1.0f, StrokeMode::Erase});
    Drawing back;
    REQUIRE(rbRead(rbWrite(big), back));
    REQUIRE(rbSame(big, back));
}

// ---- spacing ----

TEST_CASE("litepaint accepts any ASCII whitespace between numbers and reads the same picture", "[io][robust]")
{
    std::string tabbed = kRbV3, crlf = kRbV3, spaced = kRbV3;
    for (char& c : tabbed)
        if (c == ' ')
            c = '\t';
    crlf.clear();
    for (char c : kRbV3)
    {
        if (c == '\n')
            crlf += '\r';
        crlf += c;
    }
    spaced.clear();
    for (char c : kRbV3)
    {
        spaced += c;
        if (c == ' ' || c == '\n')
            spaced += "  \n \t";
    }
    for (const std::string& text : {tabbed, crlf, spaced})
    {
        Drawing d;
        REQUIRE(rbRead(text, d));
        REQUIRE(rbSame(d, rbPicture()));
    }
}

TEST_CASE("litepaint does not take a non-ASCII space or a NUL for whitespace", "[io][robust]")
{
    std::string nbsp = kRbV3, nul = kRbV3;
    nbsp.replace(nbsp.find(' '), 1, "\xC2\xA0");
    nul.replace(nul.find(' '), 1, std::string(1, '\0'));
    REQUIRE_FALSE(rbReadChecked(nbsp));
    REQUIRE_FALSE(rbReadChecked(nul));
}

// ---- damage: every token, every bad value ----

TEST_CASE("litepaint: replacing any one token with a bad value never gives an unsound drawing", "[io][robust]")
{
    const std::vector<std::string> hostile{"",           "-1",         "+1",       "0",         "1",
                                           "2",          "255",        "256",      "-0",        "1e999",
                                           "-1e999",     "nan",        "inf",      "-inf",      "0x10",
                                           "1.5",        "1e2",        "99999999999999999999",  "18446744073709551615",
                                           "18446744073709551616",     "\xD9\xA3", "\xC2\xA0",  "A",
                                           std::string(100, '9'),      "LITEPAINT3", "LITEPAINT9"};
    for (const std::string& original : {kRbV1, kRbV2, kRbV3})
    {
        const auto spans = rbTokenSpans(original);
        int accepted = 0, refused = 0;
        for (const auto& [start, length] : spans)
            for (const std::string& bad : hostile)
            {
                std::string text = original;
                text.replace(start, length, bad);
                (rbReadChecked(text) ? accepted : refused)++;
            }
        REQUIRE(refused > 0); // the harness does catch things...
        REQUIRE(accepted > 0); // ...and replacing a coordinate with another number is a perfectly good file
    }
}

TEST_CASE("litepaint: removing or doubling any one token never gives an unsound drawing", "[io][robust]")
{
    for (const std::string& original : {kRbV1, kRbV2, kRbV3})
        for (const auto& [start, length] : rbTokenSpans(original))
        {
            std::string removed = original, doubled = original;
            removed.erase(start, length + 1);
            doubled.insert(start, original.substr(start, length) + " ");
            rbReadChecked(removed);
            rbReadChecked(doubled);
        }
}

TEST_CASE("litepaint survives a few thousand random byte mutations of a real file", "[io][robust]")
{
    std::mt19937 rng(20240607); // fixed: the same files every run
    const std::string alphabet = "0123456789 \n\t-+.eExXnNaAfF\r,\xFF";
    int accepted = 0, refused = 0;
    for (int round = 0; round < 4000; ++round)
    {
        std::string text = (round % 3 == 0) ? kRbV2 : kRbV3;
        const int edits = 1 + static_cast<int>(rng() % 3);
        for (int e = 0; e < edits && !text.empty(); ++e)
        {
            const size_t at = rng() % text.size();
            switch (rng() % 5)
            {
            case 0: text[at] = alphabet[rng() % alphabet.size()]; break;                            // change a byte
            case 1: text.erase(at, 1 + rng() % 3); break;                                           // delete some
            case 2: text.insert(at, 1, alphabet[rng() % alphabet.size()]); break;                    // insert a byte
            case 3: text.insert(at, text.substr(at, 1 + rng() % 8)); break;                          // repeat a piece
            default: text.resize(at); break;                                                         // cut it short
            }
        }
        (rbReadChecked(text) ? accepted : refused)++;
    }
    REQUIRE(refused > 1000);
    REQUIRE(accepted > 100);
}

// ---- locale ----

TEST_CASE("litepaint writes the same bytes under any locale", "[io][robust]")
{
    // Under a locale that groups digits the old writer wrote "1.056", and the
    // file could not be read again.
    Drawing d;
    d.setSize(1056, 2048);
    for (int i = 0; i < 1234; ++i)
        d.addStroke(Stroke{{Point{static_cast<float>(i) + 0.5f, 1234.5f}}, Rgba8{255, 200, 100, 255}, 2.5f});
    const std::string classic = rbWrite(d);
    for (const std::locale& loc : {std::locale(std::locale::classic(), new RbGrouping),
                                   std::locale(std::locale::classic(), new RbCommaDecimal)})
    {
        std::ostringstream out;
        out.imbue(loc);
        litepaint::write(out, d);
        REQUIRE(out.str() == classic);
    }
    REQUIRE(classic.find("\n1056 2048\n1234\n") != std::string::npos);
}

TEST_CASE("litepaint reads the same bytes under any locale", "[io][robust]")
{
    for (const std::locale& loc : {std::locale(std::locale::classic(), new RbGrouping),
                                   std::locale(std::locale::classic(), new RbCommaDecimal)})
    {
        std::istringstream in(kRbV3);
        in.imbue(loc);
        Drawing d;
        REQUIRE(litepaint::read(in, d));
        REQUIRE(rbSame(d, rbPicture()));
    }
}

TEST_CASE("litepaint save and load work while the program's own locale is not the classic one", "[io][robust]")
{
    const std::locale before = std::locale::global(std::locale(std::locale::classic(), new RbGrouping));
    const std::string path = (std::filesystem::temp_directory_path() / "paint_test_locale_roundtrip.litepaint").string();
    const Drawing d = rbPicture();
    Drawing d1000;
    d1000.setSize(2000, 3000);
    REQUIRE(litepaint::save(d, path));
    Drawing back;
    const bool ok = litepaint::load(back, path);
    REQUIRE(litepaint::save(d1000, path));
    Drawing back1000;
    const bool ok1000 = litepaint::load(back1000, path);
    std::locale::global(before);
    std::filesystem::remove(path);
    REQUIRE(ok);
    REQUIRE(rbSame(back, d));
    REQUIRE(ok1000);
    REQUIRE(back1000.width() == 2000);
    REQUIRE(back1000.height() == 3000);
}

// ---- what is written reads back ----

TEST_CASE("litepaint: any drawing that is written is read back bit for bit", "[io][robust]")
{
    std::mt19937 rng(77);
    const std::vector<float> awkward{0.0f, -0.0f, 0.1f, 1.0f / 3.0f, 1e-40f, std::numeric_limits<float>::denorm_min(),
                                     std::numeric_limits<float>::min(), std::numeric_limits<float>::max(),
                                     -std::numeric_limits<float>::max(), 8191.99f, 3.4e10f, 1e-7f, 123456.789f};
    const auto randomFloat = [&] {
        return rng() % 3 == 0 ? awkward[rng() % awkward.size()]
                              : std::uniform_real_distribution<float>(-9000.0f, 9000.0f)(rng);
    };
    for (int round = 0; round < 300; ++round)
    {
        Drawing d;
        d.setSize(1 + static_cast<int>(rng() % 8192), 1 + static_cast<int>(rng() % 8192));
        const int strokes = static_cast<int>(rng() % 6);
        for (int i = 0; i < strokes; ++i)
        {
            Stroke s;
            s.mode = rng() % 2 ? StrokeMode::Erase : StrokeMode::Normal;
            s.color = Rgba8{static_cast<uint8_t>(rng()), static_cast<uint8_t>(rng()), static_cast<uint8_t>(rng()),
                            static_cast<uint8_t>(rng())};
            s.width = randomFloat();
            for (int j = static_cast<int>(rng() % 9); j > 0; --j)
                s.pts.push_back(Point{randomFloat(), randomFloat()});
            d.addStroke(std::move(s));
        }
        const std::string text = rbWrite(d);
        Drawing back;
        REQUIRE(rbRead(text, back));
        REQUIRE(rbSame(d, back));
        REQUIRE(rbWrite(back) == text);
    }
}

TEST_CASE("litepaint refuses a file, leaves the open picture alone, and the next good file still opens", "[io][robust]")
{
    Drawing d = rbPicture();
    const unsigned rev = d.revision();
    REQUIRE_FALSE(rbRead(kRbV3.substr(0, kRbV3.size() - 5), d));
    REQUIRE(d.revision() == rev);
    REQUIRE(rbSame(d, rbPicture()));
    Drawing other;
    REQUIRE(rbRead(kRbV2, other));
    REQUIRE(rbRead(kRbV2, d)); // after a refusal the reader is not left in any state
    REQUIRE(rbSame(d, other));
}
