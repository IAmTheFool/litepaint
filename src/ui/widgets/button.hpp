#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"

// A text button whose label is recomputed every frame.
//
// A plain function, not a class: liteui copies a View when it is added to a
// parent, so there is nothing to keep alive after addChild().
inline View makeButton(std::function<std::string()> label, Color bg, Color hover,
                       PointerCallback onClick)
{
    Text t;
    t.label = std::move(label);
    t.fontSize = 14;
    t.color = Color{255, 255, 255};

    View b;
    b.style.padding = EdgeInsets{6, 14, 6, 14}; // top, right, bottom, left
    b.style.backgroundColor = bg;
    b.style.hoverColor = hover;
    b.style.borderRadius = 4.0f;
    b.style.flexShrink = 0; // never squeeze a button below its label
    b.style.cursor = Cursor::Pointer;
    b.onClick = std::move(onClick);
    b.addChild(t);
    return b;
}

// A button with a fixed label.
inline View makeButton(const std::string& label, Color bg, Color hover, PointerCallback onClick)
{
    return makeButton([label] { return label; }, bg, hover, std::move(onClick));
}
