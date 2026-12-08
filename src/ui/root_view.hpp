#pragma once
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/brush_bar.hpp"
#include "ui/panels/canvas_panel.hpp"
#include "ui/panels/color_popup.hpp"
#include "ui/panels/confirm_dialog.hpp"
#include "ui/panels/new_document_dialog.hpp"
#include "ui/panels/info_bar.hpp"
#include "ui/panels/palette_bar.hpp"
#include "ui/panels/tool_strip.hpp"
#include "ui/app_menus.hpp"
#include "ui/widgets/menu_model.hpp"
#include "ui/widgets/menubar.hpp"
#include "ui/widgets/topbar.hpp"

// Top-level layout and wiring only. Pinned in memory (no copy/move).
class RootView
{
public:
    RootView(AppState& state, DamagePoller& damage)
        : menus_(makeAppMenus(state))
        , menuState_(std::make_shared<MenuState>(menus_.size()))
        , palette_(state, damage), brushBar_(state, damage), info_(state), toolStrip_(state), canvas_(state, damage), colorPopup_(state, damage), newDialog_(state, damage), confirm_(state)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.height = Size::full();
        // The top bar (title, menu headers, window buttons), then the two toolbars.
        // Pressing the empty drag area closes an open menu.
        root_.addChild(makeTopBar("Paint", makeMenuHeaders(menus_, menuState_), [st = menuState_] { st->close(); }));
        root_.addChild(palette_.view());
        root_.addChild(brushBar_.view());

        // Under the bars: the tool strip on the left, the canvas taking the rest.
        body_.style.direction = FlexDirection::Row;
        body_.style.width = Size::full();
        body_.style.flexGrow = 1;
        body_.addChild(toolStrip_.view());
        body_.addChild(canvas_.view());
        root_.addChild(body_);

        // The status bar sits at the very bottom, under the body.
        root_.addChild(info_.view());

        // The menu backdrop (zIndex 90) and dropdowns (100), above the content.
        addMenuOverlay(root_, menus_, menuState_, kTopBarHeight);

        // Last child, and zIndex 100: paints and hit-tests above everything.
        root_.addChild(colorPopup_.view());
        root_.addChild(newDialog_.view()); // zIndex 150
        root_.addChild(confirm_.view()); // above the popup (zIndex 200)
    }
    RootView(const RootView&) = delete;
    RootView& operator=(const RootView&) = delete;

    View& view() { return root_; }
    const std::vector<Menu>& menus() const { return menus_; }
    std::shared_ptr<MenuState> menuState() const { return menuState_; }

private:
    std::vector<Menu> menus_;
    std::shared_ptr<MenuState> menuState_;
    PaletteBar palette_;
    BrushBar brushBar_;
    InfoBar info_;
    ToolStrip toolStrip_;
    CanvasPanel canvas_;
    ColorPopup colorPopup_;
    NewDocumentDialog newDialog_;
    ConfirmDialog confirm_;
    View body_;
    View root_;
};
