#pragma once
#include <charconv>
#include <cmath>
#include <cstddef>
#include <istream>
#include <memory>
#include <ostream>
#include <streambuf>
#include <string_view>
#include <system_error>

// Numbers in a text file, the same on every machine. The iostream operators
// follow the stream's locale: under one with digit grouping an int is written
// "1.056", under one with a decimal comma a float is read wrongly. Nothing here
// uses a locale: writing is std::to_chars and reading is std::from_chars on
// whole tokens, so what is written can always be read back.
namespace textnum
{
// ---- writing ----

inline void putInt(std::ostream& out, long long v)
{
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof buf, v);
    out.write(buf, res.ptr - buf);
}

inline void putSize(std::ostream& out, std::size_t v)
{
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof buf, v);
    out.write(buf, res.ptr - buf);
}

// The shortest text that reads back as exactly `v`. A non-finite value (which
// no tool produces) is written as 0 so the file stays readable.
inline void putFloat(std::ostream& out, float v)
{
    if (!std::isfinite(v))
        v = 0.0f;
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof buf, v);
    out.write(buf, res.ptr - buf);
}

// ---- reading ----

// No number the writer produces is longer than this. Longer tokens are refused,
// so one endless "word" in a damaged file cannot use up memory.
inline constexpr std::size_t kMaxTokenLength = 64;

// Reads whitespace-separated tokens and turns them into numbers, strictly: a
// token must be a number from its first character to its last. "+5", "0x10",
// "12abc", "5.0" for an integer and an empty token are all refused, and so is a
// float that is not finite.
class TokenReader
{
public:
    explicit TokenReader(std::istream& in) : buf_(in.good() ? in.rdbuf() : nullptr) {}

    // The next token: the bytes up to the next ASCII whitespace. False at the
    // end of the input, or when the token is longer than kMaxTokenLength. `tok`
    // is valid until the next call.
    bool next(std::string_view& tok)
    {
        if (buf_ == nullptr)
            return false;
        int c = buf_->sgetc();
        while (isSpace(c))
            c = buf_->snextc();
        if (c == std::streambuf::traits_type::eof())
            return false;
        std::size_t n = 0;
        while (c != std::streambuf::traits_type::eof() && !isSpace(c))
        {
            if (n == kMaxTokenLength)
                return false;
            chars_[n++] = static_cast<char>(c);
            c = buf_->snextc();
        }
        terminated_ = c != std::streambuf::traits_type::eof();
        tok = std::string_view(chars_, n);
        return true;
    }

    bool readInt(int& v)
    {
        std::string_view t;
        return next(t) && parse(t, v);
    }

    bool readSize(std::size_t& v)
    {
        std::string_view t;
        return next(t) && parse(t, v);
    }

    bool readFloat(float& v)
    {
        std::string_view t;
        return next(t) && parse(t, v) && std::isfinite(v);
    }

    // Whether the last token was followed by whitespace and not by the end of
    // the input. The writer ends every line with a newline, so a file that stops
    // in the middle of its last number is not mistaken for a complete one
    // ("4.25" cut to "4.2" is a valid number too).
    bool lastTokenTerminated() const { return terminated_; }

    // Whether nothing but whitespace is left. A token that is too long, a stray
    // byte or a NUL count as something left.
    bool atEnd()
    {
        if (buf_ == nullptr)
            return true;
        int c = buf_->sgetc();
        while (isSpace(c))
            c = buf_->snextc();
        return c == std::streambuf::traits_type::eof();
    }

private:
    static bool isSpace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }

    template <class T>
    static bool parse(std::string_view t, T& v)
    {
        const char* begin = std::to_address(t.begin());
        const char* end = std::to_address(t.end());
        const auto res = std::from_chars(begin, end, v);
        return res.ec == std::errc{} && res.ptr == end;
    }

    std::streambuf* buf_;
    char chars_[kMaxTokenLength];
    bool terminated_ = false;
};
} // namespace textnum