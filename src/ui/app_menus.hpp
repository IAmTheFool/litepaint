#pragma once
#include <vector>
#include "state/image_commands.hpp"
#include "state/selection_commands.hpp"
#include "ui/selection_file_commands.hpp"
#include "liteui.hpp"
#include "core/tools/tool_registry.hpp"
#include "state/app_state.hpp"
#include "ui/file_commands.hpp"
#include "ui/widgets/menu_model.hpp"

// The menus of Paint: File, Edit, Image, View, Tool, Help. They replace the old "file / zoom"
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
    // F12 is Paint's key; Ctrl+Shift+S is what every other program uses, so it stays too.
    file.items.emplace_back("Save As...", Key::F12, KeyModifiers{}, [&state] { saveAsCommand(state); }, noDialog);
    file.items.back().aliases = {{Key::S, ctrlShift}};
    // The files opened or saved last (state/recent_files.hpp), newest first, numbered. Empty slots
    // and the separator above them are not shown, so with no history the menu is as it was.
    {
        MenuItem above = MenuItem::sep();
        above.visible = [&state] { return !state.recent.empty(); };
        file.items.push_back(std::move(above));
        for (std::size_t i = 0; i < RecentFiles::kMax; ++i)
        {
            MenuItem item("", Key::Unknown, KeyModifiers{},
                          [&state, i]
                          {
                              if (i >= state.recent.size())
                                  return;
                              const std::string path = state.recent.paths()[i]; // a copy: opening moves the list
                              state.closeOverlay(Overlay::Popup);
                              openRecentGuarded(state, path);
                          },
                          noDialog);
            item.labelFn = [&state, i] { return state.recent.label(i); };
            item.visible = [&state, i] { return i < state.recent.size(); };
            file.items.push_back(std::move(item));
        }
    }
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
                            [&state, noDialog] { return noDialog() && state.canUndo(); });
    edit.items.emplace_back("Redo", Key::Y, ctrl, [&state] { state.redo(); },
                            [&state, noDialog] { return noDialog() && state.canRedo(); });
    edit.items.push_back(MenuItem::sep());
    const auto selected = [&state, noDialog] { return noDialog() && hasSelection(state); };
    edit.items.emplace_back("Cut", Key::X, ctrl, [&state] { cutSelection(state); }, selected);
    edit.items.emplace_back("Copy", Key::C, ctrl, [&state] { copySelection(state); }, selected);
    edit.items.emplace_back("Paste", Key::V, ctrl, [&state] { pasteClipboard(state); }, noDialog);
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Copy To File...", Key::Unknown, KeyModifiers{}, [&state] { copyToFileCommand(state); },
                            selected);
    edit.items.emplace_back("Paste From File...", Key::Unknown, KeyModifiers{},
                            [&state] { pasteFromFileCommand(state); }, noDialog);
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Select All", Key::A, ctrl, [&state] { selectAll(state); }, noDialog);
    edit.items.emplace_back("Invert Selection", Key::Unknown, KeyModifiers{}, [&state] { invertSelection(state); },
                            noDialog);
    edit.items.emplace_back("Crop to Selection", Key::Unknown, KeyModifiers{}, [&state] { cropToSelection(state); },
                            [&state, noDialog] { return noDialog() && canCrop(state); });
    edit.items.emplace_back("Transparent Selection", Key::Unknown, KeyModifiers{},
                            [&state] { toggleTransparentSelection(state); }, noDialog,
                            [&state] { return transparentSelection(state); });
    edit.items.push_back(MenuItem::sep());
    edit.items.emplace_back("Clear Canvas", Key::Unknown, KeyModifiers{}, [&state] { state.clearCanvas(); },
                            noDialog);

    // Crop needs a box selection; the rest act on the selection when there is one and
    // on the whole picture when there is not (state/image_commands.hpp).
    Menu image{"Image", {}};
    image.items.emplace_back("Crop", Key::Unknown, KeyModifiers{}, [&state] { cropToSelection(state); },
                             [&state, noDialog] { return noDialog() && canCrop(state); });
    image.items.push_back(MenuItem::sep());
    const auto add = [&](const char* label, Transform t) {
        image.items.emplace_back(label, Key::Unknown, KeyModifiers{}, [&state, t] { transformImage(state, t); },
                                 [&state, noDialog, t] { return noDialog() && canTransformImage(state, t); });
    };
    image.items.emplace_back("Resize and Skew...", Key::W, ctrl,
                             [&state] { state.openOverlay(Overlay::ResizeSkew); },
                             [&state, noDialog] { return noDialog() && !hasSelection(state); });
    image.items.emplace_back("Properties...", Key::E, ctrl,
                             [&state] { state.openOverlay(Overlay::Properties); },
                             [&state, noDialog] { return noDialog() && !hasSelection(state); });
    add("Rotate Right 90", Transform::RotateRight);
    add("Rotate Left 90", Transform::RotateLeft);
    add("Rotate 180", Transform::Rotate180);
    add("Flip Horizontal", Transform::FlipHorizontal);
    add("Flip Vertical", Transform::FlipVertical);
    image.items.push_back(MenuItem::sep());
    add("Invert Colors", Transform::InvertColors);

    Menu view{"View", {}};
    // Paint zooms with Ctrl+PgUp and Ctrl+PgDn. Ctrl and the plus or minus key stay as well (the plus
    // key needs Shift on many layouts, so Ctrl+Shift+= counts). Paint's Ctrl and numeric-keypad plus
    // and minus change the brush width instead, but liteui has no keypad keys, and the width keeps
    // its [ and ] (window_bindings.hpp).
    view.items.emplace_back("Zoom In", Key::PageUp, ctrl, [zoomBy] { zoomBy(kButtonZoomStep); });
    view.items.back().aliases = {{Key::Equal, ctrl}, {Key::Equal, ctrlShift}};
    view.items.emplace_back("Zoom Out", Key::PageDown, ctrl, [zoomBy] { zoomBy(1.0f / kButtonZoomStep); });
    view.items.back().aliases = {{Key::Minus, ctrl}};
    view.items.emplace_back("Actual Size (100%)", Key::N1, ctrl, [&state] { state.viewport.zoomAboutCenter(1.0f); });
    view.items.emplace_back("Fit to Window", Key::N0, ctrl, [&state] { state.viewport.requestFit(); });
    view.items.push_back(MenuItem::sep());
    // The same switches as the ribbon's Show or hide group (state/view_options.hpp).
    const auto showItem = [&](const char* label, Key key, ViewOption which)
    {
        view.items.emplace_back(label, key, key == Key::Unknown ? KeyModifiers{} : ctrl,
                                [&state, which] { state.viewOptions.toggle(which); }, noOverlay,
                                [&state, which] { return state.viewOptions.get(which); });
    };
    showItem("Rulers", Key::R, ViewOption::Rulers);
    showItem("Gridlines", Key::G, ViewOption::Gridlines);
    showItem("Status Bar", Key::Unknown, ViewOption::StatusBar);
    showItem("Thumbnail", Key::Unknown, ViewOption::Thumbnail);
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
    tool.items.emplace_back("Transparent Background", Key::Unknown, KeyModifiers{},
                            [&state] { state.colors.transparentBack = !state.colors.transparentBack; }, noOverlay,
                            [&state] { return state.colors.transparentBack; });

    Menu help{"Help", {}};
    help.items.emplace_back("About LitePaint", Key::Unknown, KeyModifiers{},
                            [&state]
                            {
                                state.closeOverlay(Overlay::Popup);
                                state.openOverlay(Overlay::About);
                            },
                            noDialog);

    return {std::move(file), std::move(edit), std::move(image), std::move(view), std::move(tool), std::move(help)};
}
