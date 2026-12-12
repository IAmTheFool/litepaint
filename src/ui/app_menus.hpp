#pragma once
#include <vector>
#include "liteui.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "ui/file_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The menus of Paint: File, Edit, View, Tool. They replace the old "file / zoom"
// toolbar, so every command that bar had is here, with its accelerator shown
// and bound (installMenuShortcuts, called from window_bindings.hpp).
//
// An item's `enabled` decides both the grey look and whether its key works:
//   file commands   wait while a dialog is up (the New dialog, "Save changes?")
//   undo / redo     wait while a dialog is up, and when there is nothing to undo
//   tools           wait while any popup or dialog is up: the hex and size
//                   fields type letters
// The state is captured by reference: AppState outlives the menus.

namespace app_menus_detail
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
} // namespace app_menus_detail

inline std::vector<Menu> makeAppMenus(AppState& state)
{
    KeyModifiers ctrl;
    ctrl.ctrl = true;
    KeyModifiers ctrlShift;
    ctrlShift.ctrl = true;
    ctrlShift.shift = true;

    auto noDialog = [&state] { return !state.overlays().dialogOpen(); };
    auto noOverlay = [&state] { return !state.overlays().any(); };
    auto zoomBy = [&state](float factor) { state.viewport.zoomAboutCenter(state.viewport.zoom() * factor); };

    Menu file{"File", {}};
    file.items.emplace_back("New...", Key::N, ctrl,
                            [&state]
                            {
                                state.closeOverlay(Overlay::Popup);
                                newCommand(state);
                            },
                            noDialog);
    file.items.emplace_back("Open...", Key::O, ctrl,
                            [&state]
                            {
                                state.closeOverlay(Overlay::Popup);
                                openCommand(state);
                            },
                            noDialog);
    file.items.emplace_back("Save", Key::S, ctrl, [&state] { saveCommand(state); }, noDialog);
    file.items.emplace_back("Save As...", Key::S, ctrlShift, [&state] { saveAsCommand(state); }, noDialog);
    file.items.push_back(MenuItem::sep());
    file.items.emplace_back("Exit", Key::Unknown, KeyModifiers{},
                            []
                            {
                                // Goes through the close guard: asks "Save changes?" first.
                                if (LiteUI* ui = LiteUI::current())
                                    ui->requestClose();
                            });

    Menu edit{"Edit", {}};
    edit.items.emplace_back("Undo", Key::Z, ctrl, [&state] { state.undo(); },
                            [&state, noDialog] { return noDialog() && state.artwork.canUndo(); });
    edit.items.emplace_back("Redo", Key::Y, ctrl, [&state] { state.redo(); },
                            [&state, noDialog] { return noDialog() && state.artwork.canRedo(); });
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Clear Canvas", Key::Unknown, KeyModifiers{}, [&state] { state.artwork.clear(); },
                            noDialog);

    Menu view{"View", {}};
    view.items.emplace_back("Zoom In", Key::Equal, ctrl, [zoomBy] { zoomBy(kButtonZoomStep); });
    view.items.emplace_back("Zoom Out", Key::Minus, ctrl, [zoomBy] { zoomBy(1.0f / kButtonZoomStep); });
    view.items.emplace_back("Actual Size (100%)", Key::N1, ctrl, [&state] { state.viewport.zoomAboutCenter(1.0f); });
    view.items.emplace_back("Fit to Window", Key::N0, ctrl, [&state] { state.viewport.requestFit(); });
    view.items.push_back(MenuItem::sep());
    // Off: the wheel scrolls and Ctrl+wheel zooms, as in Paint.
    view.items.emplace_back("Wheel Zooms", Key::Unknown, KeyModifiers{}, [&state] { state.wheelZooms = !state.wheelZooms; },
                            noOverlay, [&state] { return state.wheelZooms; });

    // One item per tool, straight from the tool table: its name, its letter
    // (no modifier), and a check mark on the selected one.
    Menu tool{"Tool", {}};
    for (ToolId id : kAllTools)
        tool.items.emplace_back(toolName(id), app_menus_detail::keyForLetter(toolKey(id)), KeyModifiers{},
                                [&state, id] { state.selectTool(id); }, noOverlay,
                                [&state, id] { return state.activeTool == id; });
    tool.items.push_back(MenuItem::sep());
    tool.items.emplace_back("Smooth Edges", Key::Unknown, KeyModifiers{}, [&state] { state.smoothEdges = !state.smoothEdges; },
                            noOverlay, [&state] { return state.smoothEdges; });

    return {std::move(file), std::move(edit), std::move(view), std::move(tool)};
}
