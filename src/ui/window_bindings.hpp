#pragma once
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "ui/text_input.hpp"
#include "ui/widgets/menu_model.hpp"
#include "ui/widgets/menubar.hpp"

// Window-level input that no single view owns: file drops anywhere in the
// window, the close request, Escape and the keyboard shortcuts. Most shortcuts
// (New / Open / Save, Undo / Redo, zoom, the tool letters) belong to the menu
// items and are bound from there, so a key and its menu entry cannot disagree.
inline void installWindowBindings(LiteUI& ui, AppState& state, const std::vector<Menu>& menus,
                                  std::shared_ptr<MenuState> menuState)
{
    // A drop on the toolbars: same result as on the canvas, no highlight.
    ui.setFileDropHandler([&state](DropEvent& e) { openDroppedGuarded(state, e.paths); });

    // Closing the window with unsaved work asks first. forceClose() is what
    // actually closes; the guard calls it at once when nothing is unsaved.
    ui.setOnCloseRequest(
        [&ui, &state]
        {
            state.guard([&ui] { ui.forceClose(); });
            if (state.askingToSave())
                ui.requestRepaint();
        });

    // The accelerators of the menu items.
    installMenuShortcuts(ui, menus, menuState,
                         [&state](Key k, const KeyModifiers& m) { return routeTextKey(state, k, m); });

    // Escape closes an open menu first, then the overlay on top, then goes to the
    // active tool (it cancels a polygon half drawn, for one).
    ui.addShortcut(KeyModifiers{}, Key::Escape,
                   [&state, menuState]
                   {
                       if (!menuState->dismiss() && !state.dismissTopOverlay())
                           state.toolKey(ToolKeyEvent{ToolKey::Escape, PointerMods{}});
                   });

    // Not in a menu: the brush size steps.
    ui.addShortcut(KeyModifiers{}, Key::LeftBracket, [&state]
                   {
                       if (!state.editingText()) // then "[" is a character
                           state.brush.stepWidth(-1);
                   });
    ui.addShortcut(KeyModifiers{}, Key::RightBracket, [&state]
                   {
                       if (!state.editingText())
                           state.brush.stepWidth(+1);
                   });
}
