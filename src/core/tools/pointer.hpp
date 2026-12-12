#pragma once
#include <cstdint>
#include "core/color/color_state.hpp"

// Plain descriptions of input, with no liteui types in them; ui/ converts.

// Which button started the gesture.
enum class PointerButton
{
    None,
    Left,
    Middle,
    Right,
};

struct PointerMods
{
    bool shift = false, ctrl = false, alt = false;
};

// Everything a tool may want to know about one pointer event.
struct PointerInfo
{
    PointerButton button = PointerButton::Left;
    float pressure = 0.5f; // 0..1; 0.5 for a mouse
    PointerMods mods;
    uint32_t pointerId = 1;
};

// The keys a tool may react to (the canvas has focus, or Escape anywhere).
enum class ToolKey
{
    Escape,
    Enter,
    Backspace,
    Delete,
};

struct ToolKeyEvent
{
    ToolKey key = ToolKey::Escape;
    PointerMods mods;
};

// Paint's rule: the left button draws with Color 1, the right button with Color 2.
// Every other button (none, middle) gets Color 1. Tools never test buttons
// themselves: the caller builds the ToolContext with the colors for the gesture.
constexpr ColorSlot slotFor(PointerButton b)
{
    return b == PointerButton::Right ? ColorSlot::Secondary : ColorSlot::Primary;
}

constexpr Rgba8 colorFor(const ColorState& colors, PointerButton b) { return colors.get(slotFor(b)); }

// The color of the other button: what a shape fills with, what a swap uses.
constexpr Rgba8 otherColorFor(const ColorState& colors, PointerButton b)
{
    return colors.get(ColorState::other(slotFor(b)));
}
