#pragma once
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "io/file_name.hpp"
#include "state/background_state.hpp"
#include "state/overlays.hpp"
#include "state/pending_action.hpp"
#include "state/recovery_state.hpp"
#include "state/tool_actions.hpp"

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
//   RecoveryState    autosaved pictures of runs that crashed, on offer or recovered
//                    (a member, `recovery`; state/recovery_commands.hpp and autosave.hpp)
//
// AppState derives from the first three so `state.artwork`, `state.brush`,
// `state.notice` and so on stay as they are; PendingAction is a private member
// reached through guard() and friends. What the user is told about the state
// (status bar text) is in state/status_text.hpp, not here.
struct AppState : ToolActions
{
    BackgroundState background;
    RecoveryState recovery;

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
    //
    // A tool may hold work that is not an undo step yet (a shape with its handles, a
    // polygon half drawn). Undo drops that first, as Paint does, and only the next
    // Undo goes back a step; canUndo() counts it, because artwork.canUndo() is false
    // while the tool's edit is open.
    bool canUndo() { return editingText() || currentTool().hasPending() || artwork.canUndo(); }
    bool canRedo() { return editingText() || (!currentTool().hasPending() && artwork.canRedo()); }

    bool undo()
    {
        if (editingText())
            return textKey(TextKeyEvent{TextKey::Undo}); // the typing, not the picture
        if (currentTool().hasPending())
            return toolKey(ToolKeyEvent{ToolKey::Escape, PointerMods{}}); // drops it
        const bool done = artwork.undo();
        if (done)
            syncViewportToArtwork();
        return done;
    }
    bool redo()
    {
        if (editingText())
            return textKey(TextKeyEvent{TextKey::Redo});
        const bool done = artwork.redo();
        if (done)
            syncViewportToArtwork();
        return done;
    }

    // Clear Canvas: whatever the tool still holds is committed first (so Undo can bring
    // it back), then the picture is cleared as one more step.
    void clearCanvas()
    {
        finishToolWork();
        artwork.clear(colors.transparentBack || artwork.activeLayer() > 0 ? Rgba8{0, 0, 0, 0} : kPageColor);
    }

    // ---- tools ----
    // The context a tool gets for an event of `button`: the document, the brush, the
    // zoom, and the colors that button draws with (left: Color 1, right: Color 2;
    // `altColor` is the other one). Built per event, so the values are current.
    void guard(std::function<void()> action)
    {
        cancelPendingSave(); // a Save As that waits for its options is dropped: the last request wins
        finishToolWork();    // a shape still being edited counts as work to save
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
        else if (*top == Overlay::Recover)
        {
            recovery.offered.clear(); // "not now": the files stay for the next start
            closeOverlay(Overlay::Recover);
        }
        else if (*top == Overlay::SaveOptions)
            cancelPendingSave(); // the "Save changes?" question, if it asked for this save, stays
        else
            closeOverlay(*top);
        return true;
    }

    // ---- file operations: the session's, plus the view and a message ----
    // These run on the calling thread. The UI uses the ones in state/file_jobs.hpp
    // (same results, the slow part on a worker); these stay for code that wants
    // the answer at once, and they are what the background ones are checked against.

    // A new page, white or (`transparent`) fully transparent. It does not touch the "transparent
    // background" switch: that is only ever changed by the user. Callers go through guard() first
    // when it may discard work. False (and a notice) when there is not enough memory for it.
    bool newDocument(int width, int height, bool transparent = false)
    {
        finishToolWork();
        if (!resetDocument(width, height, transparent ? Rgba8{0, 0, 0, 0} : kPageColor))
        {
            notice.set("Not enough memory for a picture that size");
            return false;
        }
        syncViewportToArtwork();
        notice.set("New " + std::to_string(artwork.width()) + " x " + std::to_string(artwork.height()) +
                   (transparent ? " transparent document" : " document"));
        return true;
    }

    bool openFile(const std::string& path)
    {
        finishToolWork();
        std::string error;
        if (loadFrom(path, ports.imageCodec(), error))
        {
            noteRecent(path);
            syncViewportToArtwork();
            notice.set("Opened " + title);
            return true;
        }
        notice.set(couldNot("open", path, error));
        return false;
    }

    // Makes a picture that was read elsewhere (state/file_jobs.hpp, on a worker) the
    // document. The tool is told first: it may have been busy while the file loaded.
    void adoptPicture(std::vector<Layer>&& layers, const std::string& path)
    {
        finishToolWork();
        DocumentSession::adoptLoaded(std::move(layers), path);
        noteRecent(path);
    }

    // Makes a recovery copy (state/recovery_commands.hpp, read on a worker) the document, under the name and
    // path it had. It is unsaved, whatever the file it came from says, and it is NOT a recent file.
    void adoptRecovered(std::vector<Layer>&& layers, const std::string& name, const std::string& path)
    {
        finishToolWork();
        DocumentSession::adoptLoaded(std::move(layers), path);
        title = name.empty() ? std::string("Untitled") : name;
        markUnsaved();
    }

    // A file was opened or written: it goes to the top of the File menu's list, and its folder is the
    // one to start from next time. A bare name (no folder) leaves the last folder as it was.
    void noteRecent(const std::string& path)
    {
        recent.add(path);
        if (std::string folder = folderOf(path); !folder.empty())
            lastFolder = std::move(folder);
    }

    bool saveFile(const std::string& path)
    {
        finishToolWork(); // the file holds a finished picture, not a shape being edited
        std::string error;
        if (saveTo(path, ports.imageCodec(), error, saveSettings))
        {
            noteRecent(path);
            notice.set("Saved " + title + (picturefile::flattens(path, artwork.layerCount()) ? flatSaveNote() : std::string()));
            return true;
        }
        notice.set(couldNot("save", path, error));
        return false;
    }

    // Said after a save of several layers to a flat format: the file has the picture as seen only.
    static std::string flatSaveNote() { return " as one flat picture (only .ora keeps the layers)"; }

    // "Could not open pic.png: Not a valid LitePaint file" (the reason when there is one).
    static std::string couldNot(const std::string& verb, const std::string& path, const std::string& reason)
    {
        return "Could not " + verb + " " + baseName(path) + (reason.empty() ? "" : ": " + reason);
    }

    // Ctrl+S: saves to the path of the last save or open. False, and nothing
    // written, when the document has no path yet, or its path is not a file we write (an old
    // .litepaint file): the caller asks where.
    bool saveToCurrent()
    {
        if (!hasSavePath())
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
