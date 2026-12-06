#pragma once
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "core/brush/brush.hpp"
#include "core/color/recent_colors.hpp"
#include "core/document/drawing.hpp"
#include "core/document/page_size.hpp"
#include "core/notice/notice.hpp"
#include "core/tools/tool_set.hpp"
#include "core/viewport/viewport.hpp"
#include "io/file_name.hpp"
#include "io/litepaint_file.hpp"

// Single source of truth for the app. UI code gets this by reference.
struct AppState
{
    Drawing drawing;
    Viewport viewport{kPageW, kPageH};
    Brush brush;
    ToolId activeTool = ToolId::Pen;
    ToolSet tools;
    RecentColors recentColors; // colors drawn with, newest first

    // The color picker popup. `colorPickerOpenings` counts how often it was
    // opened, so its canvases can repaint when it comes back.
    bool colorPickerOpen = false;
    unsigned colorPickerOpenings = 0;
    void openColorPicker()
    {
        colorPickerOpen = true;
        ++colorPickerOpenings;
    }
    void closeColorPicker() { colorPickerOpen = false; }
    Notice notice;
    std::string title = "Untitled";
    std::string currentPath; // where Save writes without asking; empty until the first save or open

    Tool& currentTool() { return tools.get(activeTool); }

    // ---- status bar ----
    // Where the pointer is over the canvas, in the canvas's own coordinates (what
    // the pointer events report), or nothing when it is elsewhere. Stored this
    // way, not as a document point, so the shown position stays right while the
    // view zooms or scrolls under a still pointer. Hover is not part of the
    // picture or the view: it has no revision and never repaints the canvas.
    void setHover(float x, float y)
    {
        hoverX_ = x;
        hoverY_ = y;
        hoverValid_ = true;
    }
    void clearHover() { hoverValid_ = false; }
    bool hoverValid() const { return hoverValid_; }

    // The document point under the pointer (meaningful only if hoverValid()).
    Point hoverDoc() const { return viewport.toDoc(hoverX_, hoverY_); }

    // "x, y" in document units: the pixel under the pointer, so the page's top
    // left pixel is "0, 0". Outside the page the numbers are negative or past
    // the size. Empty when the pointer is not over the canvas.
    std::string cursorText() const
    {
        if (!hoverValid_)
            return "";
        const Point p = hoverDoc();
        return std::to_string(static_cast<long>(std::floor(p.x))) + ", " +
               std::to_string(static_cast<long>(std::floor(p.y)));
    }

    // The zoom as a percentage, e.g. "75%".
    std::string zoomText() const { return std::to_string(std::lround(viewport.zoom() * 100.0f)) + "%"; }

    // One line about the document: "* title  -  816 x 1056 px  -  75%  -  12 strokes".
    // (The star means unsaved changes.)
    std::string statusText() const
    {
        const size_t n = drawing.strokes().size();
        return std::string(dirty() ? "* " : "") + title + "  -  " + std::to_string(drawing.width()) + " x " +
               std::to_string(drawing.height()) + " px  -  " + zoomText() + "  -  " + std::to_string(n) +
               (n == 1 ? " stroke" : " strokes");
    }

    // ---- unsaved changes ----
    // The drawing's revision at the last save or open. The drawing is dirty
    // when its revision moved on, so an undo past the save point counts as a
    // change too. (Redoing back to the saved picture still counts: revisions
    // only grow. A safe error: it asks once too often, never once too rarely.)
    unsigned savedRevision = 0;
    bool dirty() const { return drawing.revision() != savedRevision; }
    void markSaved() { savedRevision = drawing.revision(); }

    // Runs `action` now when there is nothing to lose. Otherwise it waits here
    // while the user answers "Save changes?", and the answer calls proceed()
    // (Save that worked, or Don't save) or cancelPending() (Cancel). A newer
    // guarded action replaces one that is still waiting: the last request wins,
    // so closing the window is never swallowed by an earlier question.
    void guard(std::function<void()> action)
    {
        if (!dirty())
        {
            action();
            return;
        }
        pendingAction_ = std::move(action);
    }
    bool askingToSave() const { return static_cast<bool>(pendingAction_); }
    void proceed()
    {
        std::function<void()> action = std::move(pendingAction_);
        pendingAction_ = nullptr;
        if (action)
            action();
    }
    void cancelPending() { pendingAction_ = nullptr; }

    // The New dialog. `newDialogOpenings` counts how often it was opened, so it
    // can refill its fields each time.
    bool newDialogOpen = false;
    unsigned newDialogOpenings = 0;
    void openNewDialog()
    {
        newDialogOpen = true;
        ++newDialogOpenings;
    }
    void closeNewDialog() { newDialogOpen = false; }

    // The view always shows the drawing's page: call after anything that can
    // change the page size.
    void syncViewportToDrawing()
    {
        viewport.setDocSize(static_cast<float>(drawing.width()), static_cast<float>(drawing.height()));
    }

    // Undo and redo. They can change the page size (a Resize step), so the
    // viewport follows. The UI calls these, never drawing.undo() directly.
    bool undo()
    {
        const bool done = drawing.undo();
        if (done)
            syncViewportToDrawing();
        return done;
    }
    bool redo()
    {
        const bool done = drawing.redo();
        if (done)
            syncViewportToDrawing();
        return done;
    }

    // A new empty page. Callers go through guard() first when it may discard work.
    void newDocument(int width, int height)
    {
        drawing.reset(width, height);
        syncViewportToDrawing();
        title = "Untitled";
        currentPath.clear();
        markSaved();
        notice.set("New " + std::to_string(drawing.width()) + " x " + std::to_string(drawing.height()) +
                   " document");
    }

    bool openFile(const std::string& path)
    {
        if (litepaint::load(drawing, path))
        {
            syncViewportToDrawing();
            markSaved();
            currentPath = path;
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
            markSaved();
            currentPath = path;
            title = baseName(path);
            notice.set("Saved " + title);
            return true;
        }
        notice.set("Could not save " + baseName(path));
        return false;
    }

    // Ctrl+S: saves to the path of the last save or open. False, and nothing
    // written, when the document has no path yet (the caller asks where).
    bool saveToCurrent()
    {
        if (currentPath.empty())
            return false;
        return saveFile(currentPath);
    }

    // A drop from the window: asks first when there is unsaved work.
    void openDroppedGuarded(const std::vector<std::string>& paths)
    {
        guard([this, paths] { openDropped(paths); });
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

private:
    std::function<void()> pendingAction_;
    float hoverX_ = 0, hoverY_ = 0;
    bool hoverValid_ = false;
};
