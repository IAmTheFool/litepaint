#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "core/image/bmp_format.hpp"
#include "core/image/raster_image.hpp"

// Writing a BMP, like Paint's four Save As types: monochrome, 16 colors, 256 colors and
// 24 bits. Always the plain 40-byte header, no compression, rows bottom to top. The
// palettes are fixed (bmp_format.hpp) and nothing is dithered, so the same picture
// always gives the same bytes. Transparent pixels are laid over white.
namespace bmp
{
inline int bitsPerPixel(Depth d)
{
    switch (d)
    {
    case Depth::Mono1: return 1;
    case Depth::Color4: return 4;
    case Depth::Color8: return 8;
    case Depth::True24: break;
    }
    return 24;
}

// Replaces `out` with the file. False with the reason in `error` (and `out` untouched) when
// the picture is empty or the file would pass the 4 GB a BMP can describe.
inline bool encode(const RasterImage& image, Depth depth, std::vector<std::uint8_t>& out, std::string& error)
{
    error.clear();
    if (!image.valid())
    {
        error = "The picture is empty";
        return false;
    }
    const int bpp = bitsPerPixel(depth);
    const std::int64_t w = image.width, h = image.height;
    const std::int64_t stride = rowStride(w, bpp);
    const std::int64_t paletteCount = bpp <= 8 ? (std::int64_t{1} << bpp) : 0;
    const std::int64_t offBits = static_cast<std::int64_t>(kFileHeaderSize + kInfoHeaderSize) + paletteCount * 4;
    const std::int64_t total = offBits + stride * h;
    if (total > 0xFFFFFFFFLL)
    {
        error = "The picture is too big for a BMP file";
        return false;
    }

    std::vector<std::uint8_t> b;
    b.reserve(static_cast<std::size_t>(total));
    b.push_back('B');
    b.push_back('M');
    put32(b, static_cast<std::uint32_t>(total));
    put32(b, 0); // reserved
    put32(b, static_cast<std::uint32_t>(offBits));
    put32(b, static_cast<std::uint32_t>(kInfoHeaderSize));
    put32(b, static_cast<std::uint32_t>(w));
    put32(b, static_cast<std::uint32_t>(h)); // positive: rows run bottom to top
    put16(b, 1);                              // planes
    put16(b, static_cast<std::uint32_t>(bpp));
    put32(b, 0); // BI_RGB
    put32(b, static_cast<std::uint32_t>(stride * h));
    put32(b, 2835); // 72 dpi
    put32(b, 2835);
    put32(b, static_cast<std::uint32_t>(paletteCount));
    put32(b, 0);

    auto entry = [&b](Rgb c)
    {
        b.push_back(c.b);
        b.push_back(c.g);
        b.push_back(c.r);
        b.push_back(0);
    };
    if (depth == Depth::Mono1)
    {
        entry({0, 0, 0});
        entry({255, 255, 255});
    }
    else if (depth == Depth::Color4)
        for (const Rgb& c : kWindows16)
            entry(c);
    else if (depth == Depth::Color8)
        for (int i = 0; i < 256; ++i)
            entry(rgb332Entry(i));

    const std::size_t pad = static_cast<std::size_t>(stride - (w * bpp + 7) / 8);
    for (std::int64_t y = h - 1; y >= 0; --y)
    {
        const std::uint8_t* px = image.rgba.data() + static_cast<std::size_t>(y * w) * 4;
        std::uint32_t bits = 0; // the pixels of the byte being filled, for 1 and 4 bits
        int filled = 0;
        for (std::int64_t x = 0; x < w; ++x, px += 4)
        {
            const int a = px[3];
            const int r = overWhite(px[0], a), g = overWhite(px[1], a), bl = overWhite(px[2], a);
            switch (depth)
            {
            case Depth::True24:
                b.push_back(static_cast<std::uint8_t>(bl));
                b.push_back(static_cast<std::uint8_t>(g));
                b.push_back(static_cast<std::uint8_t>(r));
                break;
            case Depth::Color8: b.push_back(static_cast<std::uint8_t>(rgb332Index(r, g, bl))); break;
            case Depth::Color4:
                bits = (bits << 4) | static_cast<std::uint32_t>(nearestWindows16(r, g, bl));
                if (++filled == 2)
                {
                    b.push_back(static_cast<std::uint8_t>(bits));
                    bits = 0;
                    filled = 0;
                }
                break;
            case Depth::Mono1:
                bits = (bits << 1) | (299 * r + 587 * g + 114 * bl >= 128000 ? 1u : 0u);
                if (++filled == 8)
                {
                    b.push_back(static_cast<std::uint8_t>(bits));
                    bits = 0;
                    filled = 0;
                }
                break;
            }
        }
        if (filled > 0) // the last, partly filled byte: pixels start at the high bits
        {
            const int perByte = depth == Depth::Color4 ? 2 : 8, step = depth == Depth::Color4 ? 4 : 1;
            b.push_back(static_cast<std::uint8_t>(bits << ((perByte - filled) * step)));
        }
        b.insert(b.end(), pad, 0);
    }
    out = std::move(b);
    return true;
}
} // namespace bmp
