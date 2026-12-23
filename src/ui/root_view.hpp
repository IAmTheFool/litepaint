#pragma once
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/canvas_panel.hpp"
#include "ui/panels/edit_colors_dialog.hpp"
#include "ui/panels/confirm_dialog.hpp"
#include "ui/panels/about_dialog.hpp"
#include "ui/panels/recovery_dialog.hpp"
#include "ui/panels/enlarge_dialog.hpp"
#include "ui/panels/resize_dialog.hpp"
#include "ui/panels/properties_dialog.hpp"
#include "ui/panels/save_options_dialog.hpp"
#include "ui/panels/new_document_dialog.hpp"
#include "ui/panels/info_bar.hpp"
#include "ui/panels/layers_panel.hpp"
#include "ui/panels/popup_layer.hpp"
#include "ui/panels/ribbon.hpp"
#include "ui/panels/rulers.hpp"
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
        , ribbon_(state, damage), info_(state, damage), canvas_(state, damage), layers_(state), rulers_(state, damage), popups_(state), editColors_(state, damage), newDialog_(state, damage), confirm_(state), enlarge_(state), resize_(state), properties_(state), about_(state), recovery_(state), saveOptions_(state, damage)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.height = Size::full();
        // The top bar (title, menu headers, window buttons), then the ribbon.
        // Pressing the empty drag area closes an open menu.
        root_.addChild(makeTopBar("Paint", makeMenuHeaders(menus_, menuState_), [st = menuState_] { st->close(); }));
        root_.addChild(ribbon_.view());

        // Under the ribbon: the horizontal ruler (the View tab's Rulers, hidden by default),
        // then the vertical ruler and the canvas, which takes the rest.
        root_.addChild(rulers_.top());
        body_.style.direction = FlexDirection::Row;
        body_.style.width = Size::full();
        body_.style.flexGrow = 1;
        body_.addChild(rulers_.left());
        body_.addChild(canvas_.view());
        body_.addChild(layers_.view()); // the Layers panel, right of the canvas
        root_.addChild(body_);

        // The status bar sits at the very bottom, under the body.
        root_.addChild(info_.view());

        // The menu backdrop (zIndex 90) and dropdowns (100), above the content.
        addMenuOverlay(root_, menus_, menuState_, kTopBarHeight);

        // The overlays, last children: each paints and hit-tests above everything
        // before it. The popup layer (zIndex 120, its panels 121), Edit Colors
        // (140), the New dialog (150), About (192), Recover (195), the "Save changes?" question (200), the Save options (210).
        root_.addChild(popups_.view());
        root_.addChild(editColors_.view());
        root_.addChild(newDialog_.view());
        root_.addChild(enlarge_.view());
        root_.addChild(resize_.view());
        root_.addChild(properties_.view());
        root_.addChild(about_.view()); // 192: over Resize and Properties, under the start-up question
        root_.addChild(recovery_.view()); // 195: over About, under the question
        root_.addChild(confirm_.view());
        root_.addChild(saveOptions_.view()); // above the question (210): it can open over it
    }
    RootView(const RootView&) = delete;
    RootView& operator=(const RootView&) = delete;

    View& view() { return root_; }
    const std::vector<Menu>& menus() const { return menus_; }
    std::shared_ptr<MenuState> menuState() const { return menuState_; }

private:
    std::vector<Menu> menus_;
    std::shared_ptr<MenuState> menuState_;
    Ribbon ribbon_;
    InfoBar info_;
    CanvasPanel canvas_;
    LayersPanel layers_;
    Rulers rulers_;
    PopupLayer popups_;
    EditColorsDialog editColors_;
    NewDocumentDialog newDialog_;
    ConfirmDialog confirm_;
    EnlargeDialog enlarge_;
    ResizeDialog resize_;
    PropertiesDialog properties_;
    AboutDialog about_;
    RecoveryDialog recovery_;
    SaveOptionsDialog saveOptions_;
    View body_;
    View root_;
};
