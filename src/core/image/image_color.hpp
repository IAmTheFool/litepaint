#pragma once
#include <cstdint>

// The two colour things every picture format here needs, so BMP and GIF do not each own a copy.
namespace imgcolor
{
struct Rgb
{
    std::uint8_t r = 0, g = 0, b = 0;
};

// A channel with alpha laid over the white page (the picture is opaque, Decision D5).
inline int overWhite(int c, int a) { return (c * a + 255 * (255 - a) + 127) / 255; }
} // namespace imgcolor
