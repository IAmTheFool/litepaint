#pragma once
#include <cstdlib>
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

// The recent-files list on disk: a small text file in the user's configuration folder, one path
// a line under a one-line header. Reading is forgiving (a missing, empty or damaged file is an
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

// Looks up an environment variable; null when it is not set. (std::getenv in the program.)
using GetEnv = std::function<const char*(const char*)>;

// Where the list lives: %APPDATA%\LitePaint\recent.txt on Windows, otherwise
// $XDG_CONFIG_HOME/litepaint/recent.txt, otherwise ~/.config/litepaint/recent.txt. Nothing
// when none of those variables is set (then the list simply is not kept).
inline std::optional<std::filesystem::path> configFile(const GetEnv& env)
{
    auto set = [&env](const char* name) -> std::optional<std::string>
    {
        const char* v = env(name);
        if (v == nullptr || *v == '\0')
            return std::nullopt;
        return std::string(v);
    };
    if (const auto appData = set("APPDATA"))
        return std::filesystem::path(*appData) / "LitePaint" / "recent.txt";
    if (const auto xdg = set("XDG_CONFIG_HOME"))
        return std::filesystem::path(*xdg) / "litepaint" / "recent.txt";
    if (const auto home = set("HOME"))
        return std::filesystem::path(*home) / ".config" / "litepaint" / "recent.txt";
    return std::nullopt;
}

// The real environment. getenv is "not thread safe" only against another thread changing the
// environment (setenv, putenv), and nothing here does; this is called once, from the App
// constructor, before any worker thread exists. Everything else takes the lookup as a
// parameter, which is how the tests give it a made-up environment.
inline std::optional<std::filesystem::path> configFile()
{
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996) // MSVC's "getenv may be unsafe": the same reasoning as the NOLINT below
#endif
    // NOLINTNEXTLINE(concurrency-mt-unsafe)
    auto file = configFile([](const char* name) { return std::getenv(name); });
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
    return file;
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
