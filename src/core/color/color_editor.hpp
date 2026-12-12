#pragma once
#include <algorithm>
#include <cmath>
#include "core/color/color_picker.hpp"
#include "core/color/hsl.hpp"

// The working color of the Edit Colors dialog. It is not the document's color
// until the user presses OK. Built on ColorPicker, which keeps hue, saturation and
// value (a gray has no hue, and dragging to a corner must not lose the bar's
// position); red/green/blue and hue/saturation/lightness are two more ways to set
// the same color. No UI.
class ColorEditor
{
public:
    // Starts editing `c`.
    void begin(const Rgba8& c) { picker_.follow(c); }

    Rgba8 color() const { return picker_.color(); }
    ColorPicker& picker() { return picker_; }
    const ColorPicker& picker() const { return picker_; }

    // Bumped by every change: a view repaints and refills its fields by comparing it.
    unsigned revision() const { return picker_.revision(); }

    // Channel 0 = red, 1 = green, 2 = blue; the value is clamped to 0..255.
    void setChannel(int channel, int value)
    {
        Rgba8 c = color();
        const auto v = static_cast<uint8_t>(std::clamp(value, 0, 255));
        if (channel == 0)
            c.r = v;
        else if (channel == 1)
            c.g = v;
        else if (channel == 2)
            c.b = v;
        else
            return;
        picker_.follow(c);
    }

    // Hue, saturation and lightness as the dialog shows them. A gray keeps the hue
    // the user had, so dragging saturation back up does not jump to red.
    Hsl hsl() const
    {
        Hsl out = toHsl(color());
        if (out.s == 0)
            out.h = static_cast<int>(std::floor(picker_.hsv().h + 0.5f)) % 360;
        return out;
    }

    void setHsl(const Hsl& in)
    {
        Hsl h = in;
        h.h = ((h.h % 360) + 360) % 360;
        h.s = std::clamp(h.s, 0, 100);
        h.l = std::clamp(h.l, 0, 100);
        picker_.follow(fromHsl(h));
        if (h.s == 0 || h.l == 0 || h.l == 100)
            picker_.setHue(static_cast<float>(h.h)); // the color has no hue: remember the typed one
    }

private:
    ColorPicker picker_;
};
