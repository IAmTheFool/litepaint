#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "core/tools/tool_registry.hpp"
#include "ui/file_commands.hpp"

namespace window_bindings_detail
{
// The key for a tool's letter (core knows the letter, liteui knows the key).
// Any upper-case letter works, so a new tool needs nothing here.
static_assert(static_cast<int>(Key::Z) - static_cast<int>(Key::A) == 25, "liteui's letter keys must run A to Z");

inline Key keyForLetter(char c)
{
    if (c < 'A' || c > 'Z')
        return Key::Unknown;
    return static_cast<Key>(static_cast<int>(Key::A) + (c - 'A'));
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
    ui.addShortcut(ctrl, Key::Z, [&state] { state.undo(); });
    ui.addShortcut(ctrl, Key::Y, [&state] { state.redo(); });
    ui.addShortcut(KeyModifiers{}, Key::LeftBracket, [&state] { state.brush.stepWidth(-1); });
    ui.addShortcut(KeyModifiers{}, Key::RightBracket, [&state] { state.brush.stepWidth(+1); });
    ui.addShortcut(KeyModifiers{}, Key::Escape, [&state] { state.dismissTopOverlay(); });

    // ---- tools: one plain letter each (B E L R O H, see toolKey) ----
    // Not while a popup or dialog is up: the hex and size fields type letters.
    auto noOverlay = [&state] { return !state.overlays().any(); };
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
    // Not while the "Save changes?" question or the New dialog is up (a popup
    // alone does not stop them: Ctrl+N and Ctrl+O close the color picker first).
    auto fileOk = [&state] { return !state.overlays().dialogOpen(); };
    KeyModifiers ctrlShift;
    ctrlShift.ctrl = true;
    ctrlShift.shift = true;
    ui.addShortcut(ctrl, Key::N, [&state, fileOk]
    {
        if (fileOk())
        {
            state.closeOverlay(Overlay::ColorPicker);
            newCommand(state);
        }
    });
    ui.addShortcut(ctrl, Key::O, [&state, fileOk]
    {
        if (fileOk())
        {
            state.closeOverlay(Overlay::ColorPicker);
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
