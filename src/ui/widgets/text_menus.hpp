#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "liteui.hpp"
#include "core/text/text_options.hpp"
#include "state/app_state.hpp"

// The rows of the Font and Size popups.
namespace text_menus_detail
{
inline View row(const std::string& label, float width, std::function<bool()> isOn, std::function<void()> pick)
{
    View r;
    r.style.width = Size::pixel(width);
    r.style.height = Size::pixel(26);
    r.style.flexShrink = 0;
    r.style.alignItems = Align::Center;
    r.style.direction = FlexDirection::Row;
    r.style.padding = EdgeInsets{0, 8, 0, 8};
    r.style.borderRadius = 4.0f;
    r.style.backgroundColor = [isOn] { return isOn() ? Color{58, 78, 108, 255} : Color{45, 45, 48, 255}; };
    r.style.hoverColor = Color{90, 90, 96, 255};
    r.style.cursor = Cursor::Pointer;
    Text t;
    t.label = label;
    t.fontSize = 13;
    t.color = Color{225, 225, 230};
    r.addChild(t);
    r.onClick = std::move(pick);
    return r;
}
} // namespace text_menus_detail

// Every installed family, in a list that scrolls.
inline View makeFontList(AppState& state)
{
    View list;
    list.style.direction = FlexDirection::Column;
    list.style.width = Size::pixel(250);
    list.style.height = Size::pixel(330);
    list.style.overflowY = Overflow::Scroll;
    auto add = [&](const std::string& label, const std::string& family)
    {
        list.addChild(text_menus_detail::row(
            label, 236, [&state, family] { return state.textOptions.family == family; },
            [&state, family]
            {
                state.textOptions.family = family;
                state.closeOverlay(Overlay::Popup);
            }));
    };
    add("Default font", "");
    for (const std::string& family : liteui_text::fontFamilies())
        add(family, family);
    return list;
}

inline View makeTextSizeList(AppState& state)
{
    View list;
    list.style.direction = FlexDirection::Column;
    for (const float size : kTextSizes)
        list.addChild(text_menus_detail::row(
            std::to_string(static_cast<int>(size)) + " px", 80, [&state, size] { return state.textOptions.size == size; },
            [&state, size]
            {
                state.textOptions.size = size;
                state.closeOverlay(Overlay::Popup);
            }));
    return list;
}
