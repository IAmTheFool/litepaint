#pragma once

// What the mouse wheel does over the picture, as a pure function so the rule can
// be tested without a window.
//
// Paint's way (the default): the wheel scrolls up and down, Shift+wheel scrolls
// sideways, Ctrl+wheel zooms. The setting "wheel zooms" gives the old LitePaint
// behavior: the wheel zooms, and Ctrl+wheel scrolls instead. Ctrl always swaps
// the two; Shift only picks the direction when the action is scrolling.
enum class WheelAction
{
    Zoom,
    ScrollY,
    ScrollX,
};

constexpr WheelAction wheelAction(bool ctrl, bool shift, bool wheelZooms)
{
    const bool zoom = wheelZooms != ctrl;
    if (zoom)
        return WheelAction::Zoom;
    return shift ? WheelAction::ScrollX : WheelAction::ScrollY;
}
