#pragma once
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include "core/color/hsv.hpp"
#include "core/color/palette.hpp"
#include "io/atomic_file.hpp"
#include "io/config_folder.hpp"
#include "io/recent_files_file.hpp"

// What the program remembers between runs, and the small text file it is kept in: `settings.txt`
// in the user's configuration folder (io/config_folder.hpp). The file is a convenience, never a
// need, so NOTHING here is fatal: a missing, unreadable, oversized or damaged file means the
// defaults, a line that makes no sense is skipped and the others still count, and writing is
// atomic (fileio) so a crash cannot leave half a file. No liteui, no globals: the environment is
// passed in, so it is tested with a made-up one.
//
// The format is one `key=value` per line under a header line (LF or CRLF), written in a fixed order:
//
//     LITEPAINT-SETTINGS 1
//     wheel_zooms=0                  1 or 0 (true and false are read too)
//     smooth_edges=1
//     last_folder=/home/me/Pictures  the folder of the file opened or saved last
//     custom_next=3                  the custom-color slot "Add to Custom Colors" fills next
//     custom.0=#FF8800               custom color slots 0 to 15; an empty slot has no line
//     recent=/home/me/a.png          one line per recent file, newest first, at most 10
//
// Reading: no header on the first line means no settings file at all; after it an unknown key, a line
// without `=`, a value that is not valid for its key, a line over the size limit or a path with a NUL is
// skipped; a key given twice takes the last valid value (recent files are the exception: each line is
// one file). So a key added later under the same header is simply skipped by a version that does not
// know it; a change that is not additive gets a new header, and an older version then reads defaults.
namespace settingsfile
{
inline constexpr std::string_view kHeader = "LITEPAINT-SETTINGS 1";
inline constexpr std::string_view kFileName = "settings.txt";
// The limits are the recent-files file's, which they replace: same list, same paths.
inline constexpr std::size_t kMaxRecent = recentfile::kMaxEntries;
inline constexpr std::size_t kMaxValueBytes = recentfile::kMaxLineBytes; // a longer "path" is not one
inline constexpr std::uintmax_t kMaxFileBytes = recentfile::kMaxFileBytes;
inline constexpr std::size_t kMaxKeyBytes = 16; // "custom.15", "smooth_edges" with room to spare

struct Settings
{
    bool wheelZooms = false;  // UiState::wheelZooms
    bool smoothEdges = false; // ToolState::smoothEdges
    std::string lastFolder;   // UiState::lastFolder; empty until a file was opened or saved
    std::vector<std::string> recent; // UiState::recent, newest first
    CustomColors customColors;       // ToolState::customColors

    friend bool operator==(const Settings&, const Settings&) = default;
};

namespace detail
{
// A value that fits on one line and in a path: no line break, no NUL, not too long.
inline bool storable(std::string_view v)
{
    return v.size() <= kMaxValueBytes && v.find_first_of(std::string_view("\r\n\0", 3)) == std::string_view::npos;
}

inline void appendNumber(std::string& out, std::size_t v)
{
    char buf[24];
    const auto res = std::to_chars(buf, buf + sizeof buf, v);
    out.append(buf, res.ptr);
}

inline void appendLine(std::string& out, std::string_view key, std::string_view value)
{
    out += key;
    out += '=';
    out += value;
    out += '\n';
}

// A whole token of digits (no sign, no space) as a number, or nothing.
inline std::optional<std::size_t> parseIndex(std::string_view t)
{
    std::size_t v = 0;
    const char* const begin = t.data();
    const char* const end = begin + t.size();
    const auto res = std::from_chars(begin, end, v);
    if (t.empty() || res.ec != std::errc{} || res.ptr != end)
        return std::nullopt;
    return v;
}

inline std::optional<bool> parseBool(std::string_view t)
{
    if (t == "1" || t == "true")
        return true;
    if (t == "0" || t == "false")
        return false;
    return std::nullopt;
}

// The next line of `rest` without its line break (LF or CRLF); false when nothing is left.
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

// The file's text for `s`. Always the same text for the same settings (the program compares texts to
// see whether anything changed). A path that cannot be stored on a line is left out, and at most
// kMaxRecent recent files are written.
inline std::string serialize(const Settings& s)
{
    std::string out(kHeader);
    out += '\n';
    detail::appendLine(out, "wheel_zooms", s.wheelZooms ? "1" : "0");
    detail::appendLine(out, "smooth_edges", s.smoothEdges ? "1" : "0");
    if (!s.lastFolder.empty() && detail::storable(s.lastFolder))
        detail::appendLine(out, "last_folder", s.lastFolder);
    std::string number;
    detail::appendNumber(number, s.customColors.nextSlot());
    detail::appendLine(out, "custom_next", number);
    for (std::size_t i = 0; i < CustomColors::kSlots; ++i)
        if (const auto c = s.customColors.slot(i))
        {
            std::string key = "custom.";
            detail::appendNumber(key, i);
            detail::appendLine(out, key, toHex(*c));
        }
    std::size_t n = 0;
    for (const std::string& p : s.recent)
    {
        if (n >= kMaxRecent)
            break;
        if (p.empty() || !detail::storable(p))
            continue;
        detail::appendLine(out, "recent", p);
        ++n;
    }
    return out;
}

// The settings in `text`, or nothing when it is not a settings file (the header is not the whole first
// line). Anything after the header that cannot be understood is skipped, see the top of this file.
inline std::optional<Settings> parse(std::string_view text)
{
    std::string_view rest = text, line;
    if (!detail::nextLine(rest, line) || line != kHeader)
        return std::nullopt;
    Settings s;
    CustomColors::Slots slots{};
    std::size_t next = CustomColors::kSlots; // "not said": restore() picks the first empty slot
    while (detail::nextLine(rest, line))
    {
        if (line.size() > kMaxKeyBytes + 1 + kMaxValueBytes)
            continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos || eq > kMaxKeyBytes)
            continue;
        const std::string_view key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "wheel_zooms")
        {
            if (const auto b = detail::parseBool(value))
                s.wheelZooms = *b;
        }
        else if (key == "smooth_edges")
        {
            if (const auto b = detail::parseBool(value))
                s.smoothEdges = *b;
        }
        else if (key == "last_folder")
        {
            if (!value.empty() && detail::storable(value))
                s.lastFolder = value;
        }
        else if (key == "recent")
        {
            if (!value.empty() && detail::storable(value) && s.recent.size() < kMaxRecent)
                s.recent.emplace_back(value);
        }
        else if (key == "custom_next")
        {
            if (const auto i = detail::parseIndex(value))
                next = *i; // too big a number is no slot, which restore() handles
        }
        else if (key.starts_with("custom."))
        {
            const auto i = detail::parseIndex(key.substr(7));
            const auto c = parseHex(value);
            if (i && *i < CustomColors::kSlots && c)
                slots[*i] = c;
        }
    }
    s.customColors.restore(slots, next);
    return s;
}

// Where the file lives: settings.txt in the configuration folder. Nothing when there is no such
// folder (then nothing is remembered).
inline std::optional<std::filesystem::path> configFile(const configdir::GetEnv& env)
{
    if (const auto dir = configdir::folder(env))
        return *dir / std::string(kFileName);
    return std::nullopt;
}

// The real environment (see configdir::folder()).
inline std::optional<std::filesystem::path> configFile()
{
    if (const auto dir = configdir::folder())
        return *dir / std::string(kFileName);
    return std::nullopt;
}

// The settings in the file, or nothing when it is missing, unreadable, too big or not a settings file.
inline std::optional<Settings> read(const std::filesystem::path& file)
{
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec || size > kMaxFileBytes)
        return std::nullopt;
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(text);
}

// Writes `text` as the file (and the folder it lives in, if need be). False when it could not be done;
// the caller ignores that: the settings are only a convenience.
inline bool writeText(const std::filesystem::path& file, const std::string& text)
{
    std::error_code ec;
    if (file.has_parent_path())
        std::filesystem::create_directories(file.parent_path(), ec);
    return fileio::writeBytesAtomically(file.string(), std::vector<std::uint8_t>(text.begin(), text.end()));
}

inline bool write(const std::filesystem::path& file, const Settings& s) { return writeText(file, serialize(s)); }
} // namespace settingsfile
