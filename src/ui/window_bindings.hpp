#pragma once
#include "liteui.hpp"
#include "app/app_state.hpp"
#include "core/tools/tool.hpp"
#include "ui/file_commands.hpp"

namespace window_bindings_detail
{
// The key for a tool's letter (core knows the letter, liteui knows the key).
inline Key keyForLetter(char c)
{
    switch (c)
    {
    case 'B': return Key::B;
    case 'E': return Key::E;
    case 'H': return Key::H;
    case 'L': return Key::L;
    case 'O': return Key::O;
    case 'R': return Key::R;
    }
    return Key::Unknown;
}
} // namespace window_bindings_detail

// Window-level input that no single view owns: file drops anywhere in the
// window and the keyboard shortcuts.
inline void installWindowBindings(LiteUI& ui, AppState& state)
{
    // A drop on the toolbars: same result as on the canvas, no highlight.
    ui.setFileDropHandler([&state](DropEvent& e) { state.openDroppedGuarded(e.paths); });

    // Closing the window with unsaved work asks first. forceClose() is what
    // actually closes; the guard calls it at once when nothing is unsaved.
    ui.setOnCloseRequest([&ui, &state] { state.guard([&ui] { ui.forceClose(); }); });

    // App-global shortcuts (no focusable view is needed).
    KeyModifiers ctrl;
    ctrl.ctrl = true;
    ui.addShortcut(ctrl, Key::Equal, [&state]
    { state.viewport.zoomAboutCenter(state.viewport.zoom() * kButtonZoomStep); });
    ui.addShortcut(ctrl, Key::Minus, [&state]
    { state.viewport.zoomAboutCenter(state.viewport.zoom() / kButtonZoomStep); });
    ui.addShortcut(ctrl, Key::N1, [&state] { state.viewport.zoomAboutCenter(1.0f); });
    ui.addShortcut(ctrl, Key::N0, [&state] { state.viewport.requestFit(); });
    ui.addShortcut(ctrl, Key::Z, [&state] { state.drawing.undo(); });
    ui.addShortcut(ctrl, Key::Y, [&state] { state.drawing.redo(); });
    ui.addShortcut(KeyModifiers{}, Key::LeftBracket, [&state] { state.brush.stepWidth(-1); });
    ui.addShortcut(KeyModifiers{}, Key::RightBracket, [&state] { state.brush.stepWidth(+1); });
    ui.addShortcut(KeyModifiers{}, Key::Escape, [&state]
    {
        if (state.askingToSave())
            state.cancelPending();
        else if (state.newDialogOpen)
            state.closeNewDialog();
        else
            state.closeColorPicker();
    });

    // ---- tools: one plain letter each (B E L R O H, see toolKey) ----
    // Not while a popup or dialog is up: the hex and size fields type letters.
    auto noOverlay = [&state]
    { return !state.colorPickerOpen && !state.newDialogOpen && !state.askingToSave(); };
    for (ToolId id : kAllTools)
    {
        const Key key = window_bindings_detail::keyForLetter(toolKey(id));
        ui.addShortcut(KeyModifiers{}, key, [&state, id, noOverlay]
        {
            if (noOverlay())
                state.activeTool = id;
        });
    }

    // ---- files: Ctrl+N / O / S, Ctrl+Shift+S ----
    // Not while the "Save changes?" question or the New dialog is up.
    auto fileOk = [&state] { return !state.askingToSave() && !state.newDialogOpen; };
    KeyModifiers ctrlShift;
    ctrlShift.ctrl = true;
    ctrlShift.shift = true;
    ui.addShortcut(ctrl, Key::N, [&state, fileOk]
    {
        if (fileOk())
        {
            state.closeColorPicker();
            newCommand(state);
        }
    });
    ui.addShortcut(ctrl, Key::O, [&state, fileOk]
    {
        if (fileOk())
        {
            state.closeColorPicker();
            openCommand(state);
        }
    });
    ui.addShortcut(ctrl, Key::S, [&state, fileOk]
    {
        if (fileOk())
            saveCommand(state);
    });
    ui.addShortcut(ctrlShift, Key::S, [&state, fileOk]
    {
        if (fileOk())
            saveAsCommand(state);
    });
}
