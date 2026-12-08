#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include "liteui.hpp"

// The window's top bar. The window has no native title bar (App passes
// hideTitlebar = true), so Paint draws its own:
//
//   [ File Edit View   title ........ drag area ........ ][-][□][x]
//
//   makeTopBar(title, leading, onDragPress)
//     leading      a View placed before the title: the menu headers
//     onDragPress  runs when the empty drag area is pressed, e.g. to close an
//                  open menu
//
// Add it as the FIRST child of the column root. Dragging the empty part moves
// the window; a quick second press toggles maximize. The top and right 6px of
// the bar are left free: they are the window's resize handles.

inline constexpr float kTopBarHeight = 36.0f;

namespace topbar_detail
{
constexpr const char* kIconMinimize = "\u23AF";
constexpr const char* kIconMaximize = "\u25A1";
constexpr const char* kIconRestore = "\u25A3";
constexpr const char* kIconClose = "\u00D7";

// The maximize button flips to "restore" when the vendored liteui can tell
// whether the window is maximized; an older one cannot, so it keeps "maximize".
// (A template, so the requires-check is dropped quietly when the member is missing.)
template <class Ui>
std::string maximizeGlyphFor(Ui* ui)
{
    if constexpr (requires { ui->isMaximized(); })
        return ui && ui->isMaximized() ? kIconRestore : kIconMaximize;
    else
        return kIconMaximize;
}

inline std::string maximizeGlyph() { return maximizeGlyphFor(LiteUI::current()); }

// One caption button: fixed-size box with a centered glyph. The glyph is a
// function so it can change by itself.
inline View makeCaptionButton(std::function<std::string()> glyph, Color hover, std::function<void()> action)
{
    Text t;
    t.label = std::move(glyph);
    t.fontSize = 16;
    t.color = Color{255, 255, 255};

    View b;
    b.style.direction = FlexDirection::Row;
    b.style.justifyContent = Justify::Center;
    b.style.alignItems = Align::Center;
    b.style.width = Size::pixel(46);
    b.style.height = Size::pixel(30);
    b.style.flexShrink = 0;
    b.style.borderRadius = 4.0f;
    b.style.hoverColor = hover;
    // Acts on click; the press must not reach the drag area's move grab.
    b.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
    b.onClick = [act = std::move(action)] { act(); };
    b.addChild(t);
    return b;
}
} // namespace topbar_detail

inline View makeTopBar(const std::string& title, std::optional<View> leading = std::nullopt,
                       std::function<void()> onDragPress = {})
{
    using namespace topbar_detail;

    Text titleText;
    titleText.label = std::function<std::string()>([title] { return title; });
    titleText.fontSize = 13;
    titleText.color = Color{210, 210, 210};

    View drag;
    drag.style.direction = FlexDirection::Row;
    drag.style.alignItems = Align::Center;
    drag.style.flexGrow = 1;
    drag.style.height = Size::full();
    if (leading)
        drag.style.padding = EdgeInsets{0, 0, 0, 12}; // gap after the menus
    drag.addChild(titleText);
    // Double-click is done by hand: Windows' native move loop would swallow
    // the release that a normal double-click needs.
    auto lastPress = std::make_shared<std::chrono::steady_clock::time_point>();
    drag.onPointerDown = [lastPress, onDragPress](PointerEvent& e)
    {
        LiteUI* ui = LiteUI::current();
        if (e.button != MouseButton::Left || !ui)
            return;
        if (onDragPress)
            onDragPress();
        const auto now = std::chrono::steady_clock::now();
        const bool second = now - *lastPress < std::chrono::milliseconds(400);
        *lastPress = second ? std::chrono::steady_clock::time_point{} : now;
        if (second)
            ui->requestMaximize();
        else
            ui->requestMove();
    };

    const Color hover{75, 75, 80}, closeHover{232, 17, 35};
    View bar;
    bar.style.direction = FlexDirection::Row;
    bar.style.alignItems = Align::Center;
    bar.style.gap = 2;
    bar.style.width = Size::full();
    bar.style.height = Size::pixel(kTopBarHeight);
    bar.style.flexShrink = 0;
    bar.style.padding = EdgeInsets{6, 6, 0, 12}; // top, right, bottom, left
    bar.style.backgroundColor = Color{32, 32, 35};
    if (leading)
        bar.addChild(std::move(*leading));
    bar.addChild(drag);
    bar.addChild(makeCaptionButton([] { return std::string(kIconMinimize); }, hover,
                                   []
                                   {
                                       if (LiteUI* ui = LiteUI::current())
                                           ui->requestMinimize();
                                   }));
    bar.addChild(makeCaptionButton([] { return maximizeGlyph(); }, hover,
                                   []
                                   {
                                       if (LiteUI* ui = LiteUI::current())
                                           ui->requestMaximize();
                                   }));
    bar.addChild(makeCaptionButton([] { return std::string(kIconClose); }, closeHover,
                                   []
                                   {
                                       if (LiteUI* ui = LiteUI::current())
                                           ui->requestClose();
                                   }));
    return bar;
}
