#pragma once
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "ui/save_flow.hpp"

// The file commands, shared by the buttons, the shortcuts and the "Save
// changes?" dialog, so they all behave the same. The pickers are modal and
// synchronous, so they are safe to call from a click or key handler. Writing and
// reading the file then run in the background (state/file_jobs.hpp): a command
// returns as soon as the job is started, and `onDone` (optional) runs on the UI
// thread when the job is over.

// Save / Ctrl+S: writes to the path of the last save or open without asking;
// asks where only when the document has no path yet. False when nothing was
// started (cancelled picker, or another file job is running).
inline bool saveCommand(AppState& state, JobDone onDone = {})
{
    return state.currentPath.empty() ? saveWithPicker(state, std::move(onDone))
                                     : saveToCurrentAsync(state, std::move(onDone));
}

// Save As / Ctrl+Shift+S: always asks where.
inline bool saveAsCommand(AppState& state, JobDone onDone = {}) { return saveWithPicker(state, std::move(onDone)); }

// Open / Ctrl+O: asks "Save changes?" first when there is unsaved work.
inline void openCommand(AppState& state)
{
    state.guard(
        [&state]
        {
            auto path = openFilePicker("Open Painting", {{"LiteUI Paint", "*.litepaint"}});
            if (path) // empty if the user cancelled
                openFileAsync(state, *path);
        });
}

// New / Ctrl+N: asks "Save changes?" first when there is unsaved work, then
// shows the size dialog.
inline void newCommand(AppState& state)
{
    state.guard([&state] { state.openOverlay(Overlay::NewDialog); });
}
