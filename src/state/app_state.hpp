#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "state/document_session.hpp"
#include "state/pending_action.hpp"
#include "state/tool_state.hpp"
#include "state/ui_state.hpp"
#include "core/viewport/viewport.hpp"

// Single source of truth for the app. UI code gets this by reference.
//
// It is the four parts below, side by side, plus the view of the page and the
// few operations that need more than one part (open a file AND re-fit the view
// AND tell the user). The parts do not know about each other or about AppState,
// so each is testable alone and a function that needs only one can take it:
//
//   DocumentSession  the drawing, its name and path, unsaved changes
//   ToolState        brush, tools, active tool, recent colors
//   UiState          the notice, dialogs that are open, the hover position
//   PendingAction    an action waiting for the "Save changes?" answer
//
// AppState derives from the first three so `state.drawing`, `state.brush`,
// `state.notice` and so on stay as they are; PendingAction is a private member
// reached through guard() and friends. What the user is told about the state
// (status bar text) is in state/status_text.hpp, not here.
struct AppState : DocumentSession, ToolState, UiState
{
    Viewport viewport{kPageW, kPageH};

    // The document point under the pointer (meaningful only if hoverValid()).
    Point hoverDoc() const { return viewport.toDoc(hoverX(), hoverY()); }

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

    // ---- unsaved changes ----
    // Runs `action` now when there is nothing to lose; otherwise it waits for
    // the answer to "Save changes?" (see PendingAction).
    void guard(std::function<void()> action) { pending_.request(dirty(), std::move(action)); }
    bool askingToSave() const { return pending_.waiting(); }
    void proceed() { pending_.proceed(); }
    void cancelPending() { pending_.cancel(); }

    // ---- file operations: the session's, plus the view and a message ----

    // A new empty page. Callers go through guard() first when it may discard work.
    void newDocument(int width, int height)
    {
        resetDocument(width, height);
        syncViewportToDrawing();
        notice.set("New " + std::to_string(drawing.width()) + " x " + std::to_string(drawing.height()) +
                   " document");
    }

    bool openFile(const std::string& path)
    {
        if (loadFrom(path))
        {
            syncViewportToDrawing();
            notice.set("Opened " + title);
            return true;
        }
        notice.set("Could not open " + baseName(path));
        return false;
    }

    bool saveFile(const std::string& path)
    {
        if (saveTo(path))
        {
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
    PendingAction pending_;
};
