#pragma once
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

// The small text file that sits beside an autosaved picture (`autosave-<pid>-<start>.txt` next to
// `autosave-<pid>-<start>.ora`, see io/recovery_folder.hpp) and says what the picture was: its name, the
// file it came from, when it was written and when its owner last said it was still working.
//
//     LITEPAINT-RECOVERY 1
//     saved=1766200000          seconds since 1970, when the picture was written
//     beat=1766200045           seconds since 1970, the owner's last sign of life
//     title=Sunset              the document's name (left out when it has none)
//     path=/home/me/sunset.png  the document's own file (left out when it has none)
//     image=autosave-4242-1766199900.ora   the picture file, a bare name in the same folder
//     width=800
//     height=600
//     layers=3
//
// Like the settings file it is forgiving to read: after the header an unknown key, a line without `=` or a
// value that makes no sense is skipped. UNLIKE it, three keys are needed (`saved`, `image` with a safe name,
// and the header): without them there is nothing to recover and the file is "not a recovery file". No liteui.
namespace recoveryfile
{
inline constexpr std::string_view kHeader = "LITEPAINT-RECOVERY 1";
inline constexpr std::size_t kMaxValueBytes = 4096;  // a title or a path longer than this is not one
inline constexpr std::size_t kMaxKeyBytes = 8;
inline constexpr std::uintmax_t kMaxFileBytes = std::uintmax_t{64} * 1024;
inline constexpr std::size_t kMaxImageNameBytes = 64;

struct Meta
{
    std::int64_t saved = 0; // when the picture was written
    std::int64_t beat = 0;  // when the owner last said it was alive (>= saved)
    std::string title;
    std::string path;       // the document's file; empty for a picture never saved
    std::string image;      // see goodImageName
    int width = 0;          // for the question that is asked; nothing depends on them
    int height = 0;
    std::size_t layers = 0;

    friend bool operator==(const Meta&, const Meta&) = default;
};

namespace detail
{
inline bool storable(std::string_view v)
{
    return v.size() <= kMaxValueBytes && v.find_first_of(std::string_view("\r\n\0", 3)) == std::string_view::npos;
}

template <class T>
std::optional<T> parseNumber(std::string_view t)
{
    T v{};
    const char* const begin = t.data();
    const char* const end = begin + t.size();
    const auto res = std::from_chars(begin, end, v);
    if (t.empty() || res.ec != std::errc{} || res.ptr != end)
        return std::nullopt;
    return v;
}

template <class T>
void appendNumber(std::string& out, std::string_view key, T v)
{
    char buf[24];
    const auto res = std::to_chars(buf, buf + sizeof buf, v);
    out += key;
    out += '=';
    out.append(buf, res.ptr);
    out += '\n';
}

inline void appendText(std::string& out, std::string_view key, std::string_view value)
{
    out += key;
    out += '=';
    out += value;
    out += '\n';
}

inline bool nextLine(std::string_view& rest, std::string_view& line)
{
    if (rest.empty())
        return false;
    const std::size_t nl = rest.find('\n');
    line = rest.substr(0, nl);
    rest = nl == std::string_view::npos ? std::string_view{} : rest.substr(nl + 1);
    if (!line.empty() && line.back() == '\r')
        line.remove_suffix(1);
    return true;
}
} // namespace detail

// A picture file's name as the meta file may name it: a bare name of letters, digits, dot, dash and
// underscore ending in .ora, with no folder part and no "..". A file we are given is only ever a name IN the
// recovery folder, so a doctored meta file cannot point the program at some other file.
inline bool goodImageName(std::string_view n)
{
    if (n.size() < 5 || n.size() > kMaxImageNameBytes || n.front() == '.' || !n.ends_with(".ora") || n.find("..") != std::string_view::npos)
        return false;
    for (const char c : n)
    {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
        if (!ok)
            return false;
    }
    return true;
}

// The file's text. A title or path that does not fit on a line is left out.
inline std::string serialize(const Meta& m)
{
    std::string out(kHeader);
    out += '\n';
    detail::appendNumber(out, "saved", m.saved);
    detail::appendNumber(out, "beat", m.beat);
    if (!m.title.empty() && detail::storable(m.title))
        detail::appendText(out, "title", m.title);
    if (!m.path.empty() && detail::storable(m.path))
        detail::appendText(out, "path", m.path);
    detail::appendText(out, "image", m.image);
    detail::appendNumber(out, "width", m.width);
    detail::appendNumber(out, "height", m.height);
    detail::appendNumber(out, "layers", m.layers);
    return out;
}

// The meta in `text`, or nothing when it is not a recovery file (wrong header, or `saved` or a good `image`
// missing). A `beat` that is not said is `saved`.
inline std::optional<Meta> parse(std::string_view text)
{
    std::string_view rest = text, line;
    if (!detail::nextLine(rest, line) || line != kHeader)
        return std::nullopt;
    Meta m;
    std::optional<std::int64_t> saved, beat;
    while (detail::nextLine(rest, line))
    {
        if (line.size() > kMaxKeyBytes + 1 + kMaxValueBytes)
            continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos || eq > kMaxKeyBytes)
            continue;
        const std::string_view key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "saved")
        {
            if (const auto n = detail::parseNumber<std::int64_t>(value)) // a later broken line keeps the good one
                saved = n;
        }
        else if (key == "beat")
        {
            if (const auto n = detail::parseNumber<std::int64_t>(value))
                beat = n;
        }
        else if (key == "title")
        {
            if (detail::storable(value))
                m.title = value;
        }
        else if (key == "path")
        {
            if (detail::storable(value))
                m.path = value;
        }
        else if (key == "image")
        {
            if (goodImageName(value))
                m.image = value;
        }
        else if (key == "width" || key == "height")
        {
            const auto n = detail::parseNumber<int>(value);
            if (n && *n >= 0 && *n <= (1 << 20))
                (key == "width" ? m.width : m.height) = *n;
        }
        else if (key == "layers")
        {
            const auto n = detail::parseNumber<std::size_t>(value);
            if (n && *n <= 1024)
                m.layers = *n;
        }
    }
    if (!saved || m.image.empty())
        return std::nullopt;
    m.saved = *saved;
    m.beat = beat.value_or(*saved);
    return m;
}
} // namespace recoveryfile
