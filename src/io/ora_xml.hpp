#pragma once
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

// The small amount of XML and number text an OpenRaster file needs (io/ora_file.hpp): escaping, the opacity
// as a decimal, and a tolerant reader of the tags of stack.xml. Pure functions, locale-independent (whole
// numbers and std::from_chars only).
namespace ora
{

inline std::string escapeXml(const std::string& s)
{
    std::string out;
    for (const char c : s)
        switch (c)
        {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out += c;
        }
    return out;
}

inline std::string unescapeXml(std::string_view s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] != '&')
        {
            out += s[i];
            continue;
        }
        const std::size_t semi = s.find(';', i);
        if (semi == std::string_view::npos || semi - i > 10)
        {
            out += s[i];
            continue;
        }
        const std::string_view name = s.substr(i + 1, semi - i - 1);
        if (name == "amp")
            out += '&';
        else if (name == "lt")
            out += '<';
        else if (name == "gt")
            out += '>';
        else if (name == "quot")
            out += '"';
        else if (name == "apos")
            out += '\'';
        else if (name.size() > 1 && name[0] == '#')
        {
            unsigned code = 0;
            const bool hex = name[1] == 'x';
            const std::string_view digits = name.substr(hex ? 2 : 1);
            const auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), code, hex ? 16 : 10);
            if (ec != std::errc{} || end != digits.data() + digits.size() || code == 0 || code > 0x10FFFF)
            {
                out += s[i];
                continue;
            }
            if (code < 0x80)
                out += static_cast<char>(code);
            else if (code < 0x800)
                out += {static_cast<char>(0xC0 | (code >> 6)), static_cast<char>(0x80 | (code & 0x3F))};
            else if (code < 0x10000)
                out += {static_cast<char>(0xE0 | (code >> 12)), static_cast<char>(0x80 | ((code >> 6) & 0x3F)), static_cast<char>(0x80 | (code & 0x3F))};
            else
                out += {static_cast<char>(0xF0 | (code >> 18)), static_cast<char>(0x80 | ((code >> 12) & 0x3F)),
                        static_cast<char>(0x80 | ((code >> 6) & 0x3F)), static_cast<char>(0x80 | (code & 0x3F))};
        }
        else
        {
            out += s[i];
            continue;
        }
        i = semi;
    }
    return out;
}

// 0 to 255 as "0.0000" to "1.0000". Whole numbers only, so the text does not depend on the locale, and
// reading it back (parseOpacity) gives the same value for every one of the 256.
inline std::string opacityText(std::uint8_t opacity)
{
    const int n = (opacity * 10000 + 127) / 255;
    std::string frac = std::to_string(n % 10000);
    return std::to_string(n / 10000) + "." + std::string(4 - frac.size(), '0') + frac;
}

// "0.5", "1", ".25": a number from 0 to 1 as 0 to 255. Anything else (letters, a negative, above 1) is nothing.
inline std::optional<std::uint8_t> parseOpacity(const std::string& text)
{
    if (text.empty() || text.size() > 12)
        return std::nullopt;
    std::string t = text;
    if (t.front() == '.')
        t.insert(t.begin(), '0');
    double v = 0;
    const auto [end, ec] = std::from_chars(t.data(), t.data() + t.size(), v);
    if (ec != std::errc{} || end != t.data() + t.size() || !(v >= 0.0) || v > 1.0)
        return std::nullopt;
    return static_cast<std::uint8_t>(v * 255.0 + 0.5);
}

namespace detail
{
// The attributes of one tag, `<name a="1" b='2' ...>`, with their values unescaped.
struct Tag
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> attrs;
    const std::string* get(const std::string& key) const
    {
        for (const auto& [k, v] : attrs)
            if (k == key)
                return &v;
        return nullptr;
    }
};

inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// The opening and self-closing tags of `xml`, in order. Comments, declarations, text and closing tags are
// skipped; a tag that is not closed ends the list.
inline std::vector<Tag> tags(const std::string& xml)
{
    std::vector<Tag> out;
    std::size_t i = 0;
    while ((i = xml.find('<', i)) != std::string::npos)
    {
        if (xml.compare(i, 4, "<!--") == 0)
        {
            const std::size_t end = xml.find("-->", i + 4);
            if (end == std::string::npos)
                break;
            i = end + 3;
            continue;
        }
        const std::size_t close = [&]
        {
            char quote = 0; // a '>' inside an attribute value does not end the tag
            for (std::size_t j = i + 1; j < xml.size(); ++j)
            {
                if (quote)
                    quote = xml[j] == quote ? 0 : quote;
                else if (xml[j] == '"' || xml[j] == '\'')
                    quote = xml[j];
                else if (xml[j] == '>')
                    return j;
            }
            return std::string::npos;
        }();
        if (close == std::string::npos)
            break;
        const std::string_view body(xml.data() + i + 1, close - i - 1);
        i = close + 1;
        if (body.empty() || body[0] == '/' || body[0] == '?' || body[0] == '!')
            continue;
        Tag t;
        std::size_t p = 0;
        while (p < body.size() && !isSpace(body[p]) && body[p] != '/')
            t.name += body[p++];
        while (p < body.size())
        {
            while (p < body.size() && (isSpace(body[p]) || body[p] == '/'))
                ++p;
            std::string key;
            while (p < body.size() && body[p] != '=' && !isSpace(body[p]) && body[p] != '/')
                key += body[p++];
            while (p < body.size() && isSpace(body[p]))
                ++p;
            if (p >= body.size() || body[p] != '=')
                continue;
            ++p;
            while (p < body.size() && isSpace(body[p]))
                ++p;
            if (p >= body.size() || (body[p] != '"' && body[p] != '\''))
                continue;
            const char q = body[p++];
            const std::size_t end = body.find(q, p);
            if (end == std::string_view::npos)
                break;
            t.attrs.emplace_back(key, unescapeXml(body.substr(p, end - p)));
            p = end + 1;
        }
        out.push_back(std::move(t));
    }
    return out;
}

inline std::optional<int> parseInt(const std::string* s)
{
    if (!s || s->empty())
        return std::nullopt;
    int v = 0;
    const auto [end, ec] = std::from_chars(s->data(), s->data() + s->size(), v);
    if (ec != std::errc{} || end != s->data() + s->size())
        return std::nullopt;
    return v;
}
} // namespace detail

} // namespace ora
