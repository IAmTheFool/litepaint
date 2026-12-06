#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/save_flow.hpp"

// The file commands, shared by the buttons, the shortcuts and the "Save
// changes?" dialog, so they all behave the same. The pickers are modal and
// synchronous, so they are safe to call from a click or key handler.

// Save / Ctrl+S: writes to the path of the last save or open without asking;
// asks where only when the document has no path yet.
inline bool saveCommand(AppState& state)
{
    return state.currentPath.empty() ? saveWithPicker(state) : state.saveToCurrent();
}

// Save As / Ctrl+Shift+S: always asks where.
inline bool saveAsCommand(AppState& state) { return saveWithPicker(state); }

// Open / Ctrl+O: asks "Save changes?" first when there is unsaved work.
inline void openCommand(AppState& state)
{
    state.guard(
        [&state]
        {
            auto path = openFilePicker("Open Painting", {{"LiteUI Paint", "*.litepaint"}});
            if (path) // empty if the user cancelled
                state.openFile(*path);
        });
}

// New / Ctrl+N: asks "Save changes?" first when there is unsaved work, then
// shows the size dialog.
inline void newCommand(AppState& state)
{
    state.guard([&state] { state.openOverlay(Overlay::NewDialog); });
}
