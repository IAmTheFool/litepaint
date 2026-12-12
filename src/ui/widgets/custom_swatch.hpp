#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/color_convert.hpp"

// Slot `i` of the custom colors: a dashed-looking empty box until a color is saved
// there. Click uses the color (an empty slot opens Edit Colors instead);
// right-click sets Color 2.
inline View makeCustomSwatch(AppState& state, std::size_t i, float size = 22)
{
    View v;
    v.style.width = Size::pixel(size);
    v.style.height = Size::pixel(size);
    v.style.flexShrink = 0;
    v.style.borderRadius = 4.0f;
    v.style.borderWidth = 1.0f;
    v.style.borderColor = Color{110, 110, 115, 255};
    v.style.backgroundColor = [&state, i]
    {
        const auto c = state.customColors.slot(i);
        return c ? toColor(*c) : Color{38, 38, 41, 255};
    };
    v.style.cursor = Cursor::Pointer;
    v.tooltip = "Custom color. Right-click: Color 2";
    v.onClick = [&state, i]
    {
        if (const auto c = state.customColors.slot(i))
            state.colors.get(state.colors.active) = *c;
        else
            state.openEditColors(state.colors.active);
    };
    v.onContextMenu = [&state, i](PointerEvent&)
    {
        if (const auto c = state.customColors.slot(i))
            state.colors.color2 = *c;
    };
    return v;
}
