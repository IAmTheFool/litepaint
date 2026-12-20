#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "io/recent_files_file.hpp"
#include "io/settings_file.hpp"
#include "state/app_state.hpp"

// What the program remembers between runs: which parts of AppState go into the settings file
// (io/settings_file.hpp holds the format) and when the file is written. No liteui, no globals.
//
// The remembered parts are the recent files, the last folder, the custom colors, the wheel mode
// (UiState::wheelZooms) and smoothing (ToolState::smoothEdges). They are plain fields the UI changes
// directly, with no hook to tell anyone, so nothing here listens: App asks saveIfChanged() about
// once a second and once more when the window closes, and a write happens only when the file's text
// would differ from the one last read or written.
inline settingsfile::Settings captureSettings(const AppState& a)
{
    settingsfile::Settings s;
    s.wheelZooms = a.wheelZooms;
    s.smoothEdges = a.smoothEdges;
    s.lastFolder = a.lastFolder;
    s.recent = a.recent.paths();
    s.customColors = a.customColors;
    return s;
}

// Puts `s` into the state. The recent list is loaded, not changed (no onChange call).
inline void applySettings(AppState& a, const settingsfile::Settings& s)
{
    a.wheelZooms = s.wheelZooms;
    a.smoothEdges = s.smoothEdges;
    a.lastFolder = s.lastFolder;
    a.recent.load(s.recent);
    a.customColors = s.customColors;
}

class SettingsStore
{
public:
    SettingsStore() = default; // no file: nothing is remembered, nothing is written

    // `file` is the settings file (nothing when there is no configuration folder). `oldRecentFile` is
    // where earlier versions kept the recent files (recent.txt): when there is no usable settings file
    // yet, that list is carried over once, and the first save then writes it into the settings file.
    explicit SettingsStore(std::optional<std::filesystem::path> file,
                           std::optional<std::filesystem::path> oldRecentFile = std::nullopt)
        : file_(std::move(file)), oldRecent_(std::move(oldRecentFile))
    {
    }

    // Reads the file into `a`. A missing or damaged file leaves the defaults, with no message: the
    // settings are only a convenience. Call once, before anything else changes the state.
    void load(AppState& a)
    {
        if (!file_)
            return;
        bool carriedOver = false;
        if (const auto s = settingsfile::read(*file_))
            applySettings(a, *s);
        else if (oldRecent_)
        {
            a.recent.load(recentfile::load(*oldRecent_));
            carriedOver = !a.recent.empty();
        }
        // Nothing is written until something differs from what was just read; a list carried over
        // from the old file differs from "no settings file", so that one is written at once.
        lastText_ = carriedOver ? std::string() : settingsfile::serialize(captureSettings(a));
    }

    // Writes the file when the state's settings differ from the last ones read or written. True when
    // the file was written. A write that failed (a folder that cannot be made, a full disk) is not
    // tried again until the settings change again.
    bool saveIfChanged(const AppState& a)
    {
        if (!file_)
            return false;
        std::string text = settingsfile::serialize(captureSettings(a));
        if (text == lastText_)
            return false;
        const bool written = settingsfile::writeText(*file_, text);
        lastText_ = std::move(text);
        return written;
    }

private:
    std::optional<std::filesystem::path> file_;
    std::optional<std::filesystem::path> oldRecent_;
    std::string lastText_;
};
