#pragma once
#include <string>
#include <vector>
#include "ui/panels/ribbon_clipboard.hpp"
#include "ui/panels/ribbon_image.hpp"
#include "ui/panels/ribbon_text.hpp"
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "ui/panels/ribbon_colors.hpp"
#include "ui/panels/ribbon_tools.hpp"
#include "ui/panels/ribbon_view.hpp"
#include "ui/widgets/tab_bar.hpp"

// The ribbon under the menu bar (Decision D6): a tab bar (Home, View) and the
// content of the selected tab. It replaces the old palette bar, brush bar and tool
// strip. The menus stay: they carry the keyboard shortcuts and the File commands.
//
//   Home   Clipboard, Image, Tools, Shapes, Size, Colors
//   View   Zoom, Show or hide, Options
//
// Which tab shows is UiState::ribbonTab; both tabs exist all the time and the
// other is hidden through Style::display, so a switch rebuilds nothing.
class Ribbon
{
public:
    static constexpr float kContentHeight = 100;

    Ribbon(AppState& state, DamagePoller& damage)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.flexShrink = 0;
        root_.style.backgroundColor = Color{45, 45, 48};
        root_.style.padding = EdgeInsets{4, 10, 0, 10};

        root_.addChild(makeTabBar({"Home", "View", "Text"}, [&state] { return state.ribbonTab; },
                                  [&state](int i) { state.ribbonTab = i; }));

        View home;
        home.style.direction = FlexDirection::Row;
        home.style.alignItems = Align::Stretch;
        home.addChild(makeClipboardGroup(state));
        home.addChild(makeImageGroup(state));
        home.addChild(makeToolsGroup(state));
        home.addChild(makeShapesGroup(state));
        home.addChild(makeSizeGroup(state, damage));
        home.addChild(makeColorsGroup(state));
        root_.addChild(tab(state, 0, std::move(home)));
        root_.addChild(tab(state, 1, makeViewTab(state, damage)));
        root_.addChild(tab(state, AppState::kTextTab, makeTextTab(state)));
    }
    Ribbon(const Ribbon&) = delete;
    Ribbon& operator=(const Ribbon&) = delete;

    View& view() { return root_; }

private:
    static View tab(AppState& state, int index, View content)
    {
        View t;
        t.style.height = Size::pixel(kContentHeight);
        t.style.flexShrink = 0;
        t.style.display = [&state, index] { return state.ribbonTab == index ? Display::Flex : Display::None; };
        t.addChild(std::move(content));
        return t;
    }

    View root_;
};
