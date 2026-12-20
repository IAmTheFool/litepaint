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

// Save / Ctrl+S: writes to the path of the last save or open without asking, at the JPEG
// quality and BMP type of the last Save As; asks where when the document has no path yet or its
// path is not a file we write (an old .litepaint file: Save As suggests a PNG beside it). False
// when nothing was started (cancelled picker, or another file job is running).
inline bool saveCommand(AppState& state, JobDone onDone = {})
{
    return state.hasSavePath() ? saveToCurrentAsync(state, std::move(onDone)) : saveWithPicker(state, std::move(onDone));
}

// Save As / Ctrl+Shift+S: always asks where.
inline bool saveAsCommand(AppState& state, JobDone onDone = {}) { return saveWithPicker(state, std::move(onDone)); }

// Open / Ctrl+O: asks "Save changes?" first when there is unsaved work.
inline void openCommand(AppState& state)
{
    state.guard(
        [&state]
        {
            // Opens in the folder of the file opened or saved last (a folder that is gone is ignored).
            auto path = openFilePicker("Open", pickerFilters(openFileTypes()), state.lastFolder);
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
