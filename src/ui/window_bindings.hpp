#pragma once
#include "liteui.hpp"
#include "app/app_state.hpp"

// Window-level input that no single view owns: file drops anywhere in the
// window and the keyboard shortcuts.
inline void installWindowBindings(LiteUI& ui, AppState& state)
{
    // A drop on the toolbars: same result as on the canvas, no highlight.
    ui.setFileDropHandler([&state](DropEvent& e) { state.openDropped(e.paths); });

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
}
