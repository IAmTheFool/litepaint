#pragma once
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

// The folder LitePaint keeps what it remembers between runs in: %APPDATA%\LitePaint on Windows,
// otherwise $XDG_CONFIG_HOME/litepaint, otherwise ~/.config/litepaint. Nothing when none of those
// variables is set (then nothing is remembered). The settings file and the old recent-files file
// are both in it (io/settings_file.hpp, io/recent_files_file.hpp). No liteui, no globals: the
// environment is passed in, so it is tested with a made-up one.
namespace configdir
{
// Looks up an environment variable; null when it is not set. (std::getenv in the program.)
using GetEnv = std::function<const char*(const char*)>;

inline std::optional<std::filesystem::path> folder(const GetEnv& env)
{
    auto set = [&env](const char* name) -> std::optional<std::string>
    {
        const char* v = env(name);
        if (v == nullptr || *v == '\0')
            return std::nullopt;
        return std::string(v);
    };
    if (const auto appData = set("APPDATA"))
        return std::filesystem::path(*appData) / "LitePaint";
    if (const auto xdg = set("XDG_CONFIG_HOME"))
        return std::filesystem::path(*xdg) / "litepaint";
    if (const auto home = set("HOME"))
        return std::filesystem::path(*home) / ".config" / "litepaint";
    return std::nullopt;
}

// The real environment. getenv is "not thread safe" only against another thread changing the
// environment (setenv, putenv), and nothing here does; this is called once, from the App
// constructor, before any worker thread exists. Everything else takes the lookup as a
// parameter, which is how the tests give it a made-up environment.
inline std::optional<std::filesystem::path> folder()
{
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996) // MSVC's "getenv may be unsafe": the same reasoning as the NOLINT below
#endif
    // NOLINTNEXTLINE(concurrency-mt-unsafe)
    auto dir = folder([](const char* name) { return std::getenv(name); });
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
    return dir;
}
} // namespace configdir
