// io/text_numbers.hpp: numbers in a text file, strictly and without a locale.

namespace
{
// A locale that would break the iostream operators: a decimal comma, and a dot
// between groups of three digits.
struct TnCommaDecimal : std::numpunct<char>
{
    char do_decimal_point() const override { return ','; }
};
struct TnGrouping : std::numpunct<char>
{
    char do_thousands_sep() const override { return '.'; }
    std::string do_grouping() const override { return "\3"; }
};

std::vector<std::string> tnTokens(const std::string& text)
{
    std::istringstream in(text);
    textnum::TokenReader reader(in);
    std::vector<std::string> out;
    std::string_view tok;
    while (reader.next(tok))
        out.emplace_back(tok);
    return out;
}

bool tnInt(const std::string& text, int& v)
{
    std::istringstream in(text);
    textnum::TokenReader reader(in);
    return reader.readInt(v);
}
bool tnSize(const std::string& text, size_t& v)
{
    std::istringstream in(text);
    textnum::TokenReader reader(in);
    return reader.readSize(v);
}
bool tnFloat(const std::string& text, float& v)
{
    std::istringstream in(text);
    textnum::TokenReader reader(in);
    return reader.readFloat(v);
}
} // namespace

TEST_CASE("TokenReader splits on every kind of ASCII whitespace and skips runs", "[textnum]")
{
    const std::vector<std::string> expected{"a", "b", "c", "d", "e", "f"};
    REQUIRE(tnTokens("a b\tc\nd\r\ne\v\ff") == expected);
    REQUIRE(tnTokens("  \n\t a   b \r\n\r\n c d e f \n") == expected);
}

TEST_CASE("TokenReader has no token in an empty or blank input", "[textnum]")
{
    REQUIRE(tnTokens("").empty());
    REQUIRE(tnTokens(" \n\t\r\n ").empty());
}

TEST_CASE("TokenReader does not treat a non-ASCII space or a NUL as whitespace", "[textnum]")
{
    REQUIRE(tnTokens("a\xC2\xA0" "b") == std::vector<std::string>{"a\xC2\xA0" "b"});
    REQUIRE(tnTokens(std::string("a\0b c", 5)) == (std::vector<std::string>{std::string("a\0b", 3), "c"}));
}

TEST_CASE("TokenReader readInt takes whole, plain integers only", "[textnum]")
{
    int v = 7;
    for (auto [text, value] : {std::pair<const char*, int>{"0", 0}, {"-5", -5}, {"816", 816}, {"2147483647", 2147483647},
                               {"-2147483648", -2147483647 - 1}, {"007", 7}})
    {
        REQUIRE(tnInt(text, v));
        REQUIRE(v == value);
    }
    for (const char* bad : {"+5", "0x10", "12abc", "5.0", "1e2", "-", "--5", "2147483648", "99999999999", "\xD9\xA3", "abc"})
        REQUIRE_FALSE(tnInt(bad, v));
    REQUIRE_FALSE(tnInt("", v));
}

TEST_CASE("TokenReader readSize takes whole, unsigned integers only", "[textnum]")
{
    size_t v = 7;
    REQUIRE(tnSize("0", v));
    REQUIRE(v == 0);
    REQUIRE(tnSize("18446744073709551615", v));
    REQUIRE(v == std::numeric_limits<size_t>::max());
    for (const char* bad : {"-1", "-0", "+1", "0x1", "1.0", "1e2", "18446744073709551616", "12abc", ""})
        REQUIRE_FALSE(tnSize(bad, v));
}

TEST_CASE("TokenReader readFloat takes whole, finite numbers only", "[textnum]")
{
    float v = 0;
    for (auto [text, value] : {std::pair<const char*, float>{"0", 0.0f}, {"1.5", 1.5f}, {"-2.25", -2.25f}, {"1e-07", 1e-7f},
                               {"3.4e38", 3.4e38f}, {"1e-40", 1e-40f}, {"5", 5.0f}, {"1e2", 100.0f}})
    {
        REQUIRE(tnFloat(text, v));
        REQUIRE(v == value);
    }
    REQUIRE(tnFloat("-0", v));
    REQUIRE(std::signbit(v)); // negative zero stays negative zero
    for (const char* bad : {"nan", "inf", "-inf", "infinity", "NaN", "1e999", "-1e999", "1,5", "0x1p3", "+1.5", "1.5f", "1.5.2", "--1"})
        REQUIRE_FALSE(tnFloat(bad, v));
}

TEST_CASE("TokenReader refuses a token longer than kMaxTokenLength", "[textnum]")
{
    std::string_view tok;
    {
        std::istringstream in(std::string(textnum::kMaxTokenLength, '7') + " x");
        textnum::TokenReader r(in);
        REQUIRE(r.next(tok));
        REQUIRE(tok.size() == textnum::kMaxTokenLength);
    }
    {
        std::istringstream in(std::string(textnum::kMaxTokenLength + 1, '7') + " x");
        textnum::TokenReader r(in);
        REQUIRE_FALSE(r.next(tok));
    }
    {
        std::istringstream in(std::string(10'000'000, '9')); // NOLINT(bugprone-string-constructor): one endless word, refused not stored
        textnum::TokenReader r(in);
        REQUIRE_FALSE(r.next(tok));
    }
}

TEST_CASE("TokenReader says whether the last token was followed by whitespace", "[textnum]")
{
    std::string_view tok;
    for (auto [text, terminated] : {std::pair<const char*, bool>{"5 6\n", true}, {"5 6 ", true}, {"5 6\r\n", true},
                                    {"5 6", false}, {"5", false}, {"5\n", true}})
    {
        std::istringstream in(text);
        textnum::TokenReader r(in);
        while (r.next(tok))
        {
        }
        REQUIRE(r.lastTokenTerminated() == terminated);
    }
}

TEST_CASE("TokenReader reads the same under any locale", "[textnum]")
{
    for (const std::locale& loc : {std::locale(std::locale::classic(), new TnCommaDecimal),
                                   std::locale(std::locale::classic(), new TnGrouping)})
    {
        std::istringstream in("1056 -7 2.5 3\n");
        in.imbue(loc);
        textnum::TokenReader r(in);
        int a = 0, b = 0;
        float c = 0;
        size_t d = 0;
        REQUIRE(r.readInt(a));
        REQUIRE(r.readInt(b));
        REQUIRE(r.readFloat(c));
        REQUIRE(r.readSize(d));
        REQUIRE(a == 1056);
        REQUIRE(b == -7);
        REQUIRE(c == 2.5f);
        REQUIRE(d == 3);
    }
}

TEST_CASE("TokenReader on a stream that has already failed reads nothing", "[textnum]")
{
    std::istringstream in("1 2 3");
    in.setstate(std::ios::failbit);
    textnum::TokenReader r(in);
    std::string_view tok;
    REQUIRE_FALSE(r.next(tok));
}

TEST_CASE("textnum writes plain digits under any locale", "[textnum]")
{
    std::ostringstream out;
    out.imbue(std::locale(std::locale::classic(), new TnGrouping));
    textnum::putInt(out, 1234567);
    out.put(' ');
    textnum::putInt(out, -8192);
    out.put(' ');
    textnum::putSize(out, 1000);
    out.put(' ');
    textnum::putFloat(out, 1234.5f);
    REQUIRE(out.str() == "1234567 -8192 1000 1234.5");

    std::ostringstream comma;
    comma.imbue(std::locale(std::locale::classic(), new TnCommaDecimal));
    textnum::putFloat(comma, 0.25f);
    REQUIRE(comma.str() == "0.25");
}

TEST_CASE("textnum putFloat writes a non-finite value as 0 and every float back exactly", "[textnum]")
{
    std::ostringstream bad;
    textnum::putFloat(bad, std::numeric_limits<float>::quiet_NaN());
    bad.put(' ');
    textnum::putFloat(bad, std::numeric_limits<float>::infinity());
    REQUIRE(bad.str() == "0 0");

    for (float v : {0.0f, -0.0f, 0.1f, 1.0f / 3.0f, 1e-40f, std::numeric_limits<float>::denorm_min(),
                    std::numeric_limits<float>::min(), std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
                    8191.99f, 3.4e10f})
    {
        std::ostringstream out;
        textnum::putFloat(out, v);
        float back = 123.0f;
        REQUIRE(tnFloat(out.str(), back));
        REQUIRE(std::bit_cast<uint32_t>(back) == std::bit_cast<uint32_t>(v)); // the same bits, the sign of zero included
    }
}
