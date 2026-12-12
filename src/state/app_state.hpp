#pragma once
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "state/background_state.hpp"
#include "state/document_session.hpp"
#include "state/overlays.hpp"
#include "state/pending_action.hpp"
#include "state/ports.hpp"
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
//   DocumentSession  the artwork, its name and path, unsaved changes
//   ToolState        brush, the two colors, tools, active tool, recent colors
//   UiState          the notice, dialogs that are open, the hover position
//   PendingAction    an action waiting for the "Save changes?" answer
//   BackgroundState  the file job running on a worker thread, if any (a member,
//                    `background`, not a base: its few names are not the state's)
//   Ports            the image codec and the clipboard, as interfaces App fills in
//                    (a member, `ports`, like `background`)
//
// AppState derives from the first three so `state.artwork`, `state.brush`,
// `state.notice` and so on stay as they are; PendingAction is a private member
// reached through guard() and friends. What the user is told about the state
// (status bar text) is in state/status_text.hpp, not here.
struct AppState : DocumentSession, ToolState, UiState
{
    Viewport viewport{kPageW, kPageH};
    BackgroundState background;
    Ports ports;

    // The document point under the pointer (meaningful only if hoverValid()).
    Point hoverDoc() const { return viewport.toDoc(hoverX(), hoverY()); }

    // The view always shows the artwork's page: call after anything that can
    // change the page size.
    void syncViewportToArtwork()
    {
        viewport.setDocSize(static_cast<float>(artwork.width()), static_cast<float>(artwork.height()));
    }

    // Undo and redo. They can change the page size (a Resize step), so the
    // viewport follows. The UI calls these, never artwork.undo() directly.
    bool undo()
    {
        const bool done = artwork.undo();
        if (done)
            syncViewportToArtwork();
        return done;
    }
    bool redo()
    {
        const bool done = artwork.redo();
        if (done)
            syncViewportToArtwork();
        return done;
    }

    // ---- tools ----
    // The context a tool gets for an event of `button`: the document, the brush, the
    // zoom, and the colors that button draws with (left: Color 1, right: Color 2;
    // `altColor` is the other one). Built per event, so the values are current.
    ToolContext toolContext(PointerButton button = PointerButton::Left)
    {
        return ToolContext{artwork,  brush,  viewport.pxScale(), smoothEdges,
                           colorFor(colors, button), otherColorFor(colors, button)};
    }

    // Makes `id` the active tool: the old tool is deactivated first (it commits or
    // drops what it still holds), then the new one is activated. Selecting the
    // active tool again, or a value that is not a tool, does nothing. A gesture
    // already running still belongs to the tool that started it.
    void selectTool(ToolId id)
    {
        if (id == activeTool || static_cast<std::size_t>(id) >= kToolCount)
            return;
        ToolContext ctx = toolContext();
        tools.get(activeTool).deactivate(ctx);
        activeTool = id;
        tools.get(id).activate(ctx);
    }

    // A key for the active tool. True when the tool used it.
    bool toolKey(const ToolKeyEvent& e)
    {
        ToolContext ctx = toolContext();
        return currentTool().onKey(ctx, e);
    }

    // ---- unsaved changes ----
    // Runs `action` now when there is nothing to lose; otherwise it waits for
    // the answer to "Save changes?" (see PendingAction), and the ConfirmSave
    // overlay is open exactly as long as it waits.
    void guard(std::function<void()> action)
    {
        pending_.request(dirty(), std::move(action));
        syncConfirmOverlay();
    }
    bool askingToSave() const { return pending_.waiting(); }
    void proceed()
    {
        pending_.proceed();
        syncConfirmOverlay(); // the action may have asked a new question
    }
    void cancelPending()
    {
        pending_.cancel();
        syncConfirmOverlay();
    }

    // ---- overlays ----
    // Closes the overlay that is on top: the "Save changes?" question counts as
    // Cancel, a dialog or popup just closes. Returns false when none was open.
    // This is what Escape does.
    bool dismissTopOverlay()
    {
        const std::optional<Overlay> top = overlays_.top();
        if (!top)
            return false;
        if (*top == Overlay::ConfirmSave)
            cancelPending();
        else
            closeOverlay(*top);
        return true;
    }

    // ---- file operations: the session's, plus the view and a message ----
    // These run on the calling thread. The UI uses the ones in state/file_jobs.hpp
    // (same results, the slow part on a worker); these stay for code that wants
    // the answer at once, and they are what the background ones are checked against.

    // A new white page. Callers go through guard() first when it may discard work.
    // False (and a notice) when there is not enough memory for it.
    bool newDocument(int width, int height)
    {
        if (!resetDocument(width, height))
        {
            notice.set("Not enough memory for a picture that size");
            return false;
        }
        syncViewportToArtwork();
        notice.set("New " + std::to_string(artwork.width()) + " x " + std::to_string(artwork.height()) + " document");
        return true;
    }

    bool openFile(const std::string& path)
    {
        std::string error;
        if (loadFrom(path, ports.imageCodec(), error))
        {
            syncViewportToArtwork();
            notice.set("Opened " + title);
            return true;
        }
        notice.set(couldNot("open", path, error));
        return false;
    }

    bool saveFile(const std::string& path)
    {
        std::string error;
        if (saveTo(path, ports.imageCodec(), error))
        {
            notice.set("Saved " + title);
            return true;
        }
        notice.set(couldNot("save", path, error));
        return false;
    }

    // "Could not open pic.png: Not a valid LitePaint file" (the reason when there is one).
    static std::string couldNot(const std::string& verb, const std::string& path, const std::string& reason)
    {
        return "Could not " + verb + " " + baseName(path) + (reason.empty() ? "" : ": " + reason);
    }

    // Ctrl+S: saves to the path of the last save or open. False, and nothing
    // written, when the document has no path yet (the caller asks where).
    bool saveToCurrent()
    {
        if (currentPath.empty())
            return false;
        return saveFile(currentPath);
    }

    // Paths from a file drop (an empty list means text was dropped instead).
    // Opens the first file that loads.
    void openDropped(const std::vector<std::string>& paths)
    {
        if (paths.empty())
        {
            notice.set("Drop a picture file, not text");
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
    // ConfirmSave is open iff an action is waiting, and nothing else can change it.
    void syncConfirmOverlay()
    {
        if (pending_.waiting() && !overlays_.isOpen(Overlay::ConfirmSave))
            overlays_.open(Overlay::ConfirmSave);
        else if (!pending_.waiting())
            overlays_.close(Overlay::ConfirmSave);
    }

    PendingAction pending_;
};
