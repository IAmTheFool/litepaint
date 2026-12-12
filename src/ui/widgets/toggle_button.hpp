#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"

// A button that is on or off: a text label with a lit background while on.
// `isOn` is read live; `toggle` runs on a click.
inline View makeToggleButton(const std::string& label, float width, std::function<bool()> isOn,
                             std::function<void()> toggle, std::string tooltip = "")
{
    View b;
    b.style.width = Size::pixel(width);
    b.style.height = Size::pixel(28);
    b.style.flexShrink = 0;
    b.style.justifyContent = Justify::Center;
    b.style.alignItems = Align::Center;
    b.style.borderRadius = 6.0f;
    b.style.borderWidth = [isOn] { return isOn() ? 2.0f : 1.0f; };
    b.style.borderColor = [isOn] { return isOn() ? Color{70, 150, 240, 255} : Color{90, 90, 95, 255}; };
    b.style.backgroundColor = [isOn] { return isOn() ? Color{58, 78, 108, 255} : Color{70, 70, 75, 255}; };
    b.style.hoverColor = Color{90, 90, 96, 255};
    b.style.cursor = Cursor::Pointer;
    b.tooltip = std::move(tooltip);
    Text t;
    t.label = label;
    t.fontSize = 13;
    t.color = Color{225, 225, 230};
    b.addChild(t);
    b.onClick = std::move(toggle);
    return b;
}
