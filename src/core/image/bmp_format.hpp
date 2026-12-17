#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>
#include "core/image/image_color.hpp"

// What the BMP reader (bmp_decode.hpp) and writer (bmp_encode.hpp) share: the byte
// helpers, the size limits and the fixed palettes. Pure, no liteui, so BMP is
// unit-tested without a window. A BMP file is a 14-byte file header, a DIB header
// (40 bytes for what the writer makes), an optional palette of 4-byte BGRX entries,
// then the rows, bottom row first, each padded to a multiple of 4 bytes.
namespace bmp
{
// The most pixels a BMP may hold (8192 x 8192, the biggest page). A header that claims
// more is refused before anything is allocated.
inline constexpr std::int64_t kMaxPixels = std::int64_t{1} << 26;

inline constexpr std::size_t kFileHeaderSize = 14;
inline constexpr std::size_t kInfoHeaderSize = 40;

// The depths LitePaint writes, like Paint's four Save As types.
enum class Depth : std::uint8_t
{
    Mono1,   // "Monochrome Bitmap": black and white
    Color4,  // "16 Color Bitmap": the 16 Windows colors
    Color8,  // "256 Color Bitmap": 3 bits of red, 3 of green, 2 of blue
    True24   // "24-bit Bitmap"
};

inline bool looksLikeBmp(std::span<const std::uint8_t> b) { return b.size() >= 2 && b[0] == 'B' && b[1] == 'M'; }

// Little-endian reads. The caller has checked that the bytes are there.
inline std::uint32_t le16(std::span<const std::uint8_t> b, std::size_t at)
{
    return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8);
}
inline std::uint32_t le32(std::span<const std::uint8_t> b, std::size_t at)
{
    return le16(b, at) | (le16(b, at + 2) << 16);
}

inline void put16(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
inline void put32(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    put16(out, v & 0xFFFF);
    put16(out, v >> 16);
}

// Bytes in one row of `width` pixels at `bpp` bits each, padded to 4.
inline std::int64_t rowStride(std::int64_t width, int bpp) { return ((width * bpp + 31) / 32) * 4; }

using Rgb = imgcolor::Rgb; // shared with the other formats (image_color.hpp)
using imgcolor::overWhite;

// The 16 Windows colors, in the order of the 4-bit palette.
inline constexpr std::array<Rgb, 16> kWindows16 = {{
    {0, 0, 0},       {128, 0, 0},   {0, 128, 0},   {128, 128, 0}, {0, 0, 128},   {128, 0, 128},
    {0, 128, 128},   {192, 192, 192}, {128, 128, 128}, {255, 0, 0},  {0, 255, 0},   {255, 255, 0},
    {0, 0, 255},     {255, 0, 255}, {0, 255, 255}, {255, 255, 255},
}};

// The index of the Windows color nearest to (r, g, b) by squared distance; the first of a tie.
inline int nearestWindows16(int r, int g, int b)
{
    int best = 0;
    int bestDist = 0x7FFFFFFF;
    for (int i = 0; i < 16; ++i)
    {
        const Rgb& c = kWindows16[static_cast<std::size_t>(i)];
        const int dr = r - c.r, dg = g - c.g, db = b - c.b;
        const int dist = dr * dr + dg * dg + db * db;
        if (dist < bestDist)
        {
            bestDist = dist;
            best = i;
        }
    }
    return best;
}

// The 256-color palette is a fixed 3-3-2 cube: index = rrrgggbb. No search per pixel, white
// and black stay exact. The entries are the levels spread over 0..255.
inline Rgb rgb332Entry(int index)
{
    const int r3 = (index >> 5) & 7, g3 = (index >> 2) & 7, b2 = index & 3;
    return {static_cast<std::uint8_t>((r3 * 255 + 3) / 7), static_cast<std::uint8_t>((g3 * 255 + 3) / 7),
            static_cast<std::uint8_t>((b2 * 255 + 1) / 3)};
}
inline int rgb332Index(int r, int g, int b)
{
    return (((r * 7 + 127) / 255) << 5) | (((g * 7 + 127) / 255) << 2) | ((b * 3 + 127) / 255);
}

} // namespace bmp
