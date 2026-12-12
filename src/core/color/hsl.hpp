#pragma once
#include <algorithm>
#include <cmath>
#include "core/color/rgba.hpp"

// Hue, saturation and lightness in whole numbers, the way the Edit Colors dialog
// shows them: hue 0..359 degrees, saturation and lightness 0..100 percent.
struct Hsl
{
    int h = 0, s = 0, l = 0;
    friend constexpr bool operator==(const Hsl&, const Hsl&) = default;
};

// RGB to HSL, each number rounded half up. A gray has s = 0 and h = 0 (its hue is
// undefined; ColorEditor keeps the hue the user had). Alpha is ignored.
inline Hsl toHsl(const Rgba8& c)
{
    const float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b});
    const float d = mx - mn;
    const float l = (mx + mn) / 2.0f;
    float h = 0.0f, s = 0.0f;
    if (d > 0.0f)
    {
        s = d / (1.0f - std::fabs(2.0f * l - 1.0f));
        if (mx == r)
            h = 60.0f * std::fmod((g - b) / d, 6.0f);
        else if (mx == g)
            h = 60.0f * ((b - r) / d + 2.0f);
        else
            h = 60.0f * ((r - g) / d + 4.0f);
        if (h < 0.0f)
            h += 360.0f;
    }
    Hsl out;
    out.h = static_cast<int>(std::floor(h + 0.5f)) % 360;
    out.s = std::clamp(static_cast<int>(std::floor(s * 100.0f + 0.5f)), 0, 100);
    out.l = std::clamp(static_cast<int>(std::floor(l * 100.0f + 0.5f)), 0, 100);
    return out;
}

// HSL to RGB (alpha 255). The hue wraps; saturation and lightness are clamped.
inline Rgba8 fromHsl(const Hsl& hsl)
{
    int hi = hsl.h % 360;
    if (hi < 0)
        hi += 360;
    const float h = static_cast<float>(hi);
    const float s = static_cast<float>(std::clamp(hsl.s, 0, 100)) / 100.0f;
    const float l = static_cast<float>(std::clamp(hsl.l, 0, 100)) / 100.0f;
    const float c = (1.0f - std::fabs(2.0f * l - 1.0f)) * s;
    const float x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
    const float m = l - c / 2.0f;
    float r = 0, g = 0, b = 0;
    switch (static_cast<int>(h / 60.0f))
    {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
    }
    auto q = [m](float v) { return static_cast<uint8_t>(std::clamp(std::floor((v + m) * 255.0f + 0.5f), 0.0f, 255.0f)); };
    return Rgba8{q(r), q(g), q(b), 255};
}
