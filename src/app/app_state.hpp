#pragma once
#include <string>
#include <vector>
#include "core/brush/brush.hpp"
#include "core/document/drawing.hpp"
#include "core/notice/notice.hpp"
#include "core/viewport/viewport.hpp"
#include "io/file_name.hpp"
#include "io/litepaint_file.hpp"

// Single source of truth for the app. UI code gets this by reference.
struct AppState
{
    Drawing drawing;
    Viewport viewport{kPageW, kPageH};
    Brush brush;
    Notice notice;
    std::string title = "Untitled";

    bool openFile(const std::string& path)
    {
        if (litepaint::load(drawing, path))
        {
            title = baseName(path);
            notice.set("Opened " + title);
            return true;
        }
        notice.set("Could not open " + baseName(path));
        return false;
    }

    bool saveFile(const std::string& path)
    {
        if (litepaint::save(drawing, path))
        {
            title = baseName(path);
            notice.set("Saved " + title);
            return true;
        }
        notice.set("Could not save " + baseName(path));
        return false;
    }

    // Paths from a file drop (an empty list means text was dropped instead).
    // Opens the first file that loads.
    void openDropped(const std::vector<std::string>& paths)
    {
        if (paths.empty())
        {
            notice.set("Drop a .litepaint file, not text");
            return;
        }
        for (const std::string& p : paths)
            if (openFile(p))
                return;
        // openFile left "Could not open <name>" for the last one tried.
        if (paths.size() > 1)
            notice.set("None of the " + std::to_string(paths.size()) + " dropped files could be opened");
    }
};
