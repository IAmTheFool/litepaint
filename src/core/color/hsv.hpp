#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "core/color/rgba.hpp"

// Hue/saturation/value. h is in degrees, any value (it is wrapped into 0..360
// on conversion); s and v are 0..1.
struct Hsv
{
    float h = 0, s = 0, v = 0;
};

// RGB to HSV. Alpha is ignored. A gray (or black) has s = 0 and h = 0: its hue
// is undefined, so the conversion picks 0.
inline Hsv toHsv(const Rgba8& c)
{
    const float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b});
    const float d = mx - mn;
    Hsv out;
    out.v = mx;
    out.s = mx == 0.0f ? 0.0f : d / mx;
    if (d == 0.0f)
        return out;
    float h;
    if (mx == r)
        h = 60.0f * std::fmod((g - b) / d, 6.0f);
    else if (mx == g)
        h = 60.0f * ((b - r) / d + 2.0f);
    else
        h = 60.0f * ((r - g) / d + 4.0f);
    if (h < 0.0f)
        h += 360.0f;
    out.h = h;
    return out;
}

// HSV to RGB (alpha 255). h wraps (360 is red again, -60 is magenta); s and v
// are clamped to 0..1. Each channel is rounded half up, once, at the end.
inline Rgba8 toRgba(const Hsv& hsv, uint8_t alpha = 255)
{
    float h = std::fmod(hsv.h, 360.0f);
    if (h < 0.0f)
        h += 360.0f;
    const float s = std::clamp(hsv.s, 0.0f, 1.0f), v = std::clamp(hsv.v, 0.0f, 1.0f);
    const float c = v * s;
    const float sector = h / 60.0f;
    const float x = c * (1.0f - std::fabs(std::fmod(sector, 2.0f) - 1.0f));
    const float m = v - c;
    float r = 0, g = 0, b = 0;
    switch (static_cast<int>(sector))
    {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break; // 5 (and 6 if rounding ever gives it)
    }
    auto u8 = [](float f) { return static_cast<uint8_t>(std::clamp(static_cast<int>(f * 255.0f + 0.5f), 0, 255)); };
    return Rgba8{u8(r + m), u8(g + m), u8(b + m), alpha};
}

// "#RRGGBB", upper case. Alpha is not written.
inline std::string toHex(const Rgba8& c)
{
    static constexpr char digits[] = "0123456789ABCDEF";
    std::string s = "#";
    for (uint8_t ch : {c.r, c.g, c.b})
    {
        s += digits[ch >> 4];
        s += digits[ch & 15];
    }
    return s;
}

// Reads "#RRGGBB", "RRGGBB", "#RGB" or "RGB" (any case, surrounding spaces
// ignored; "#F08" means "#FF0088"). Anything else gives nullopt. Alpha is 255.
inline std::optional<Rgba8> parseHex(std::string_view text)
{
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ')
        text.remove_suffix(1);
    if (!text.empty() && text.front() == '#')
        text.remove_prefix(1);
    if (text.size() != 6 && text.size() != 3)
        return std::nullopt;
    int d[6];
    for (size_t i = 0; i < text.size(); ++i)
    {
        const char ch = text[i];
        if (ch >= '0' && ch <= '9')
            d[i] = ch - '0';
        else if (ch >= 'a' && ch <= 'f')
            d[i] = ch - 'a' + 10;
        else if (ch >= 'A' && ch <= 'F')
            d[i] = ch - 'A' + 10;
        else
            return std::nullopt;
    }
    if (text.size() == 3)
        return Rgba8{static_cast<uint8_t>(d[0] * 17), static_cast<uint8_t>(d[1] * 17),
                     static_cast<uint8_t>(d[2] * 17), 255};
    return Rgba8{static_cast<uint8_t>(d[0] * 16 + d[1]), static_cast<uint8_t>(d[2] * 16 + d[3]),
                 static_cast<uint8_t>(d[4] * 16 + d[5]), 255};
}
