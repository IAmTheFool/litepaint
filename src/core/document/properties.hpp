#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include "core/document/artwork.hpp"

// Image > Properties: lengths in pixels, inches or centimetres at 96 dpi, and the
// black-and-white conversion.

enum class Unit { Pixels, Inches, Centimeters };

inline double pixelsPer(Unit u)
{
    return u == Unit::Pixels ? 1.0 : u == Unit::Inches ? 96.0 : 96.0 / 2.54;
}

// `px` as the field shows it: whole pixels, else two decimals.
inline std::string showLength(int px, Unit u)
{
    if (u == Unit::Pixels)
        return std::to_string(px);
    char text[32];
    std::snprintf(text, sizeof text, "%.2f", px / pixelsPer(u));
    return text;
}

// The typed length in pixels, clamped to a legal page size; nothing for text that
// is not a positive number.
inline std::optional<int> readLength(const std::string& text, Unit u)
{
    double v = 0;
    const char* end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, v);
    if (error != std::errc{} || stop != end || !(v > 0))
        return std::nullopt;
    const double px = std::clamp(v * pixelsPer(u), double{kMinPageSize}, double{kMaxPageSize});
    return static_cast<int>(std::lround(px));
}

// Threshold at half brightness (Rec. 601 weights). Alpha is kept.
inline Bitmap blackAndWhite(Bitmap image)
{
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
        {
            Rgba8& p = image.at(x, y);
            const std::uint8_t v = 299 * p.r + 587 * p.g + 114 * p.b >= 128000 ? 255 : 0;
            p = Rgba8{v, v, v, p.a};
        }
    return image;
}

// `src` on a canvas of w x h: kept at the top-left, cut off when smaller, and new area `fill`.
inline Bitmap resizedCanvas(const Bitmap& src, int w, int h, Rgba8 fill)
{
    Bitmap out(w, h, fill);
    out.blit(src, 0, 0);
    return out;
}
