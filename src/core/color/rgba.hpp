#pragma once
#include <cstdint>

// A plain 8-bit RGBA color. core/ never includes liteui.hpp, so it cannot use
// liteui's Color; ui/color_convert.hpp converts at the boundary.
struct Rgba8
{
    uint8_t r = 0, g = 0, b = 0, a = 255;
    friend constexpr bool operator==(const Rgba8&, const Rgba8&) = default;
};
