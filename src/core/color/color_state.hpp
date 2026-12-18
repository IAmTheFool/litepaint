#pragma once
#include "core/color/rgba.hpp"

// The two colors Paint draws with: Color 1 (the left button's) and Color 2 (the
// right button's). Opaque; the brush's opacity is applied when a stroke is made
// (Brush::strokeColor), not stored here.
enum class ColorSlot
{
    Primary,   // Color 1
    Secondary, // Color 2
};

struct ColorState
{
    Rgba8 color1{20, 20, 20, 255};
    Rgba8 color2{255, 255, 255, 255};
    // Which color a palette click or the Edit Colors dialog changes, like Paint's
    // "Color 1" / "Color 2" selector buttons. The buttons still draw with their own color.
    ColorSlot active = ColorSlot::Primary;
    // What the eraser, a lifted selection, Delete and new canvas area leave behind: Color 2 (Paint's
    // way, false), or nothing at all, a transparent pixel. Color 2 stays a real color
    // either way: drawing with the right button still draws with it.
    bool transparentBack = false;

    // What those operations leave: Color 2, or transparent when `transparentBack`.
    constexpr Rgba8 blank() const { return transparentBack ? Rgba8{0, 0, 0, 0} : color2; }

    constexpr Rgba8& get(ColorSlot slot) { return slot == ColorSlot::Primary ? color1 : color2; }
    constexpr const Rgba8& get(ColorSlot slot) const { return slot == ColorSlot::Primary ? color1 : color2; }

    static constexpr ColorSlot other(ColorSlot slot)
    {
        return slot == ColorSlot::Primary ? ColorSlot::Secondary : ColorSlot::Primary;
    }
};
