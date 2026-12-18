#pragma once
#include <cstdint>
#include "core/color/rgba.hpp"

// Pixel arithmetic, in integers only, so a picture comes out the same on every
// compiler and machine (golden hashes in the tests depend on it).
//
// THE ROUNDING RULE, used by everything here: a result is the exact value
// rounded to the nearest whole number, with an exact tie going up, and it is
// rounded ONCE, from the exact numerator (never a rounded intermediate that is
// rounded again). In code that is (numerator + divisor / 2) / divisor. Dividing
// by 255 can never produce an exact tie (255 is odd), so there "half up" never
// has to decide; it matters for the even divisors (an opacity of 50% of 255 is
// 127.5, which becomes 128).
namespace raster
{

// round(x / 255) for 0 <= x. div255(255 * v) == v for every v.
constexpr int div255(int x) { return (x + 127) / 255; }

// round(a * b / 255): `b` as a fraction of full (255 means "all of a").
constexpr std::uint8_t mul255(int a, int b) { return static_cast<std::uint8_t>(div255(a * b)); }

// The color with its alpha scaled by `coverage` / 255: how much of a pixel a
// shape covers (anti-aliased edges, stamps) turns into how opaque its paint is.
constexpr Rgba8 withCoverage(Rgba8 c, int coverage)
{
    c.a = mul255(c.a, coverage);
    return c;
}

// `dst` with `coverage` / 255 of it taken away ("destination out"): how the eraser makes a pixel
// transparent. The alpha shrinks by that fraction (rounded once); the color stays, so a
// half-erased pixel is the same paint, half as thick. When nothing is left the result is THE
// transparent pixel {0, 0, 0, 0}, so every fully erased pixel is equal to every other (a fill, the
// color eraser and the history's "one color" squares rely on that).
constexpr Rgba8 erased(Rgba8 dst, int coverage)
{
    const std::uint8_t a = mul255(dst.a, 255 - coverage);
    if (a == 0)
        return Rgba8{0, 0, 0, 0};
    dst.a = a;
    return dst;
}

// Equal as pictures: the same color, or both fully transparent (whatever their r g b hold: a
// PNG may carry any color under an alpha of 0, and nobody can see it).
constexpr bool sameColor(Rgba8 a, Rgba8 b) { return a == b || (a.a == 0 && b.a == 0); }

// `src` painted over `dst` ("source over"), both straight alpha.
//
//   result alpha = sa + da * (1 - sa)
//   result color = (sc * sa + dc * da * (1 - sa)) / result alpha
//
// with each channel and the alpha rounded once (see the rule above). An opaque
// source gives the source, a fully transparent one gives the destination, and an
// opaque destination stays opaque, so over an opaque pixel this is just
// (sc * sa + dc * (255 - sa)) / 255  per channel.
constexpr Rgba8 over(Rgba8 dst, Rgba8 src)
{
    const int sa = src.a, da = dst.a;
    if (sa == 255)
        return src;
    if (sa == 0)
        return dst;
    if (da == 255)
    {
        const int inv = 255 - sa;
        return Rgba8{static_cast<std::uint8_t>(div255(src.r * sa + dst.r * inv)),
                     static_cast<std::uint8_t>(div255(src.g * sa + dst.g * inv)),
                     static_cast<std::uint8_t>(div255(src.b * sa + dst.b * inv)), 255};
    }
    // General case, scaled by 255 so everything stays an integer: `outA` is the
    // result alpha times 255, and each channel is the weighted sum divided by it.
    const int outA = sa * 255 + da * (255 - sa);
    if (outA == 0)
        return Rgba8{0, 0, 0, 0};
    const int wd = da * (255 - sa); // weight of the destination, alpha times 255
    const int ws = sa * 255;        // weight of the source
    auto channel = [&](int s, int d) { return static_cast<std::uint8_t>((s * ws + d * wd + outA / 2) / outA); };
    return Rgba8{channel(src.r, dst.r), channel(src.g, dst.g), channel(src.b, dst.b),
                 static_cast<std::uint8_t>(div255(outA))};
}

} // namespace raster
