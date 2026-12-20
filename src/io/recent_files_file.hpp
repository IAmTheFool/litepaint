#pragma once
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include "io/atomic_file.hpp"
#include "io/config_folder.hpp"

// The old recent-files list on disk: a small text file in the user's configuration folder, one path
// a line under a one-line header. Since the settings file (io/settings_file.hpp) keeps the recent
// files too, this file is only READ now, once, to carry an old list over (state/settings_store.hpp);
// the program never writes it any more. Reading is forgiving (a missing, empty or damaged file is an
// empty list, never an error: it is only a convenience) and writing is atomic (fileio), so a
// crash cannot leave half a list. No liteui, no globals: the environment is passed in, so it is
// tested with a made-up one.
namespace recentfile
{
inline constexpr std::size_t kMaxEntries = 10; // the File menu lists this many (state/recent_files.hpp)
inline constexpr std::string_view kHeader = "LITEPAINT-RECENT 1";
inline constexpr std::size_t kMaxLineBytes = 4096; // a longer "path" is not one
inline constexpr std::uintmax_t kMaxFileBytes = std::uintmax_t{1} << 20;

// The file's text for `paths` (at most kMaxEntries). Paths with a line break cannot be
// stored on a line and are left out.
inline std::string serialize(const std::vector<std::string>& paths)
{
    std::string out(kHeader);
    out += '\n';
    std::size_t n = 0;
    for (const std::string& p : paths)
    {
        if (n >= kMaxEntries)
            break;
        if (p.empty() || p.size() > kMaxLineBytes || p.find_first_of("\r\n") != std::string::npos)
            continue;
        out += p;
        out += '\n';
        ++n;
    }
    return out;
}

// The paths in `text`: lines after the header (LF or CRLF), skipping blank lines, a line that
// is too long, or one with a NUL. Never more than kMaxEntries. Anything that does not
// start with the header is no list at all.
inline std::vector<std::string> parse(std::string_view text)
{
    std::vector<std::string> out;
    if (text.substr(0, kHeader.size()) != kHeader)
        return out;
    std::size_t at = text.find('\n');
    while (at != std::string_view::npos && out.size() < kMaxEntries)
    {
        const std::size_t start = at + 1;
        if (start >= text.size())
            break;
        std::size_t end = text.find('\n', start);
        std::string_view line = text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (!line.empty() && line.size() <= kMaxLineBytes && line.find('\0') == std::string_view::npos)
            out.emplace_back(line);
        at = end;
    }
    return out;
}

using GetEnv = configdir::GetEnv;

// Where the list lives: recent.txt in the configuration folder (io/config_folder.hpp). Nothing
// when there is no such folder (then the list simply is not kept).
inline std::optional<std::filesystem::path> configFile(const GetEnv& env)
{
    if (const auto dir = configdir::folder(env))
        return *dir / "recent.txt";
    return std::nullopt;
}

// The real environment (see configdir::folder()).
inline std::optional<std::filesystem::path> configFile()
{
    if (const auto dir = configdir::folder())
        return *dir / "recent.txt";
    return std::nullopt;
}

// The list in the file, or an empty one when it is missing, unreadable, too big or damaged.
inline std::vector<std::string> load(const std::filesystem::path& file)
{
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec || size > kMaxFileBytes)
        return {};
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return {};
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(text);
}

// Writes the list (and the folder it lives in, if need be). False when it could not be done; the
// caller ignores that: the list is only a convenience.
inline bool save(const std::filesystem::path& file, const std::vector<std::string>& paths)
{
    std::error_code ec;
    if (file.has_parent_path())
        std::filesystem::create_directories(file.parent_path(), ec);
    const std::string text = serialize(paths);
    return fileio::writeBytesAtomically(file.string(), std::vector<std::uint8_t>(text.begin(), text.end()));
}
} // namespace recentfile
