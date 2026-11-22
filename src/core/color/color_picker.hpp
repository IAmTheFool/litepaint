#pragma once
#include <algorithm>
#include "core/color/hsv.hpp"

// The state behind the color picker: the color as hue/saturation/value, and the
// maths from pointer positions to values. It keeps HSV (not just RGB) because a
// gray or black has no hue: dragging to a corner must not lose the hue bar's
// position. No UI.
class ColorPicker
{
public:
    const Hsv& hsv() const { return hsv_; }
    Rgba8 color() const { return toRgba(hsv_); }

    // Bumped by every change, so a view can repaint by comparing it (with !=).
    unsigned revision() const { return revision_; }

    // Follows an outside change of the color (a swatch, the hex field). When
    // the current HSV already gives `c` (red, green and blue; alpha is not
    // compared) nothing changes, which keeps the hue of a gray or black.
    void follow(const Rgba8& c)
    {
        const Rgba8 now = color();
        if (now.r == c.r && now.g == c.g && now.b == c.b)
            return;
        hsv_ = toHsv(c);
        ++revision_;
    }

    void setHue(float h)
    {
        hsv_.h = std::clamp(h, 0.0f, 360.0f);
        ++revision_;
    }

    void setSaturationValue(float s, float v)
    {
        hsv_.s = std::clamp(s, 0.0f, 1.0f);
        hsv_.v = std::clamp(v, 0.0f, 1.0f);
        ++revision_;
    }

    // A pointer at (x, y) inside a w x h saturation/value square: saturation
    // grows to the right, value grows upward. Positions outside are clamped to
    // the edge. A square with no size is ignored.
    void pickSquare(float x, float y, float w, float h)
    {
        if (w <= 0 || h <= 0)
            return;
        setSaturationValue(x / w, 1.0f - y / h);
    }

    // A pointer at x on a hue bar of width w: 0 is the left end, 360 the right.
    void pickHue(float x, float w)
    {
        if (w <= 0)
            return;
        setHue(x / w * 360.0f);
    }

private:
    Hsv hsv_{0, 0, 0};
    unsigned revision_ = 0;
};
