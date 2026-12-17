#pragma once
#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "core/image/bmp_format.hpp"
#include "core/image/raster_image.hpp"

// Reading a BMP: 1, 4, 8 bits with a palette, 16, 24 and 32 bits, bottom-up or top-down,
// with the old 12-byte header or any of the 40, 52, 56, 108 and 124-byte ones, and the
// bit-field masks of 16 and 32-bit files. RLE and embedded JPEG/PNG are refused.
//
// All or nothing: the headers are checked first, then that every byte of the pixel rows
// is really in the file, and only then is memory made, so a lying header cannot ask for
// more than the file (and the pixel limit) allows. Nothing here reads past `bytes`.
//
// A 32-bit file has an alpha channel only when it gives an alpha mask (bit fields in a
// V3, V4 or V5 header, or BI_ALPHABITFIELDS); the fourth byte of a plain 32-bit file is
// padding. A file whose alpha is zero everywhere is taken as opaque, the usual mistake of
// a writer that never sets it.
namespace bmp
{
namespace detail
{
struct Channel
{
    std::uint32_t mask = 0;
    int shift = 0;
    std::uint64_t maxValue = 0;

    // A contiguous, non-empty mask that fits `bpp` bits.
    bool set(std::uint32_t m, int bpp)
    {
        if (m == 0 || (bpp < 32 && (m >> bpp) != 0))
            return false;
        mask = m;
        shift = std::countr_zero(m);
        maxValue = m >> shift;
        return (maxValue & (maxValue + 1)) == 0; // all ones: no gaps in the mask
    }
    int of(std::uint32_t px) const
    {
        const std::uint64_t v = (px & mask) >> shift;
        return static_cast<int>((v * 255 + maxValue / 2) / maxValue);
    }
};

struct Info
{
    std::int64_t width = 0, height = 0;
    bool topDown = false;
    int bpp = 0;
    std::uint32_t clrUsed = 0;
    std::size_t paletteAt = 0;
    std::size_t paletteEntry = 4; // 3 in the old 12-byte header
    Channel red, green, blue, alpha;
    bool hasAlpha = false;
};

// Reads and checks the headers. On failure `error` says why and the result is false.
inline bool parseHeader(std::span<const std::uint8_t> b, Info& info, std::string& error)
{
    const std::uint32_t dibSize = le32(b, 14);
    std::uint32_t compression = 0;
    if (dibSize == 12)
    {
        if (le16(b, 22) != 1)
        {
            error = "Not a valid BMP header";
            return false;
        }
        info.width = le16(b, 18);
        info.height = le16(b, 20);
        info.bpp = static_cast<int>(le16(b, 24));
        info.paletteAt = kFileHeaderSize + 12;
        info.paletteEntry = 3;
    }
    else if (dibSize == 40 || dibSize == 52 || dibSize == 56 || dibSize == 108 || dibSize == 124)
    {
        if (b.size() < kFileHeaderSize + dibSize || le16(b, 26) != 1)
        {
            error = b.size() < kFileHeaderSize + dibSize ? "The BMP file is cut off" : "Not a valid BMP header";
            return false;
        }
        info.width = static_cast<std::int32_t>(le32(b, 18));
        const std::int64_t h = static_cast<std::int32_t>(le32(b, 22));
        info.topDown = h < 0;
        info.height = h < 0 ? -h : h;
        info.bpp = static_cast<int>(le16(b, 28));
        compression = le32(b, 30);
        info.clrUsed = le32(b, 46);
        info.paletteAt = kFileHeaderSize + dibSize;
    }
    else
    {
        error = "This kind of BMP header is not supported";
        return false;
    }

    const int bpp = info.bpp;
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32)
    {
        error = "This BMP color depth is not supported";
        return false;
    }
    if (compression == 1 || compression == 2)
    {
        error = "Compressed (RLE) BMP files are not supported";
        return false;
    }
    const bool fields = compression == 3 || compression == 6; // BI_BITFIELDS, BI_ALPHABITFIELDS
    if ((compression != 0 && !fields) || (fields && bpp != 16 && bpp != 32))
    {
        error = "This kind of BMP compression is not supported";
        return false;
    }
    if (bpp == 24 || bpp <= 8)
    {
        info.clrUsed = bpp <= 8 ? info.clrUsed : 0;
        return true;
    }

    // 16 and 32 bits: masks from the file, or the usual ones.
    std::uint32_t r = bpp == 16 ? 0x7C00u : 0x00FF0000u, g = bpp == 16 ? 0x03E0u : 0x0000FF00u,
                  bl = bpp == 16 ? 0x001Fu : 0x000000FFu, a = 0;
    if (fields)
    {
        const std::size_t at = kFileHeaderSize + 40; // right after the 40-byte header, or inside a bigger one
        const std::size_t count = compression == 6 || dibSize >= 56 ? 4 : 3;
        if (dibSize == 40)
        {
            if (b.size() < at + count * 4)
            {
                error = "The BMP file is cut off";
                return false;
            }
            info.paletteAt = at + count * 4;
        }
        r = le32(b, at);
        g = le32(b, at + 4);
        bl = le32(b, at + 8);
        a = count == 4 ? le32(b, at + 12) : 0;
    }
    if (!info.red.set(r, bpp) || !info.green.set(g, bpp) || !info.blue.set(bl, bpp) ||
        (a != 0 && !info.alpha.set(a, bpp)))
    {
        error = "The BMP color masks are not valid";
        return false;
    }
    info.hasAlpha = a != 0;
    return true;
}
} // namespace detail

// The picture in `bytes`, or nothing with the reason in `error`.
inline std::optional<RasterImage> decode(std::span<const std::uint8_t> b, std::string& error)
{
    error.clear();
    auto fail = [&error](const char* why) -> std::optional<RasterImage>
    {
        error = why;
        return std::nullopt;
    };
    if (!looksLikeBmp(b))
        return fail("Not a BMP picture");
    if (b.size() < kFileHeaderSize + 12)
        return fail("The BMP file is cut off");

    detail::Info info;
    if (!detail::parseHeader(b, info, error))
        return std::nullopt;
    const std::int64_t w = info.width, h = info.height;
    if (w <= 0 || h <= 0)
        return fail("The BMP picture has no size");
    if (w > kMaxPixels || h > kMaxPixels || w * h > kMaxPixels)
        return fail("The BMP picture is too big");

    // The palette (only up to 8 bits).
    std::vector<Rgb> palette;
    std::size_t paletteEnd = info.paletteAt;
    if (info.bpp <= 8)
    {
        const std::uint32_t full = 1u << info.bpp;
        const std::uint32_t count = info.clrUsed != 0 ? info.clrUsed : full;
        if (count > full)
            return fail("The BMP palette is too long");
        paletteEnd = info.paletteAt + static_cast<std::size_t>(count) * info.paletteEntry;
        if (paletteEnd > b.size())
            return fail("The BMP file is cut off");
        palette.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            const std::size_t at = info.paletteAt + static_cast<std::size_t>(i) * info.paletteEntry;
            palette.push_back({b[at + 2], b[at + 1], b[at]});
        }
    }

    // The rows: all of them must be in the file before anything is made.
    const std::uint32_t offBits = le32(b, 10);
    if (offBits < paletteEnd || offBits > b.size())
        return fail("The BMP pixel data starts in a wrong place");
    const std::int64_t stride = rowStride(w, info.bpp);
    if (static_cast<std::int64_t>(offBits) + stride * h > static_cast<std::int64_t>(b.size()))
        return fail("The BMP file is cut off");

    RasterImage out;
    out.width = static_cast<int>(w);
    out.height = static_cast<int>(h);
    out.rgba.assign(static_cast<std::size_t>(w * h) * 4, 255);
    bool sawAlpha = false;
    for (std::int64_t fy = 0; fy < h; ++fy)
    {
        const std::uint8_t* row = b.data() + offBits + static_cast<std::size_t>(fy * stride);
        const std::int64_t y = info.topDown ? fy : h - 1 - fy;
        std::uint8_t* dst = out.rgba.data() + static_cast<std::size_t>(y * w) * 4;
        for (std::int64_t x = 0; x < w; ++x, dst += 4)
        {
            switch (info.bpp)
            {
            case 24:
                dst[0] = row[x * 3 + 2];
                dst[1] = row[x * 3 + 1];
                dst[2] = row[x * 3];
                break;
            case 16:
            case 32:
            {
                const std::uint32_t px = info.bpp == 16 ? le16({row, static_cast<std::size_t>(stride)}, static_cast<std::size_t>(x) * 2)
                                                        : le32({row, static_cast<std::size_t>(stride)}, static_cast<std::size_t>(x) * 4);
                dst[0] = static_cast<std::uint8_t>(info.red.of(px));
                dst[1] = static_cast<std::uint8_t>(info.green.of(px));
                dst[2] = static_cast<std::uint8_t>(info.blue.of(px));
                if (info.hasAlpha)
                {
                    dst[3] = static_cast<std::uint8_t>(info.alpha.of(px));
                    sawAlpha = sawAlpha || dst[3] != 0;
                }
                break;
            }
            default: // 1, 4 and 8 bits: an index into the palette
            {
                std::size_t index = 0;
                const std::uint8_t cell = row[info.bpp == 8 ? x : info.bpp == 4 ? x >> 1 : x >> 3];
                if (info.bpp == 8)
                    index = cell;
                else if (info.bpp == 4)
                    index = (x & 1) != 0 ? (cell & 0x0Fu) : (cell >> 4);
                else
                    index = (cell >> static_cast<unsigned>(7 - (x & 7))) & 1u;
                if (index >= palette.size())
                    return fail("The BMP has a color that is not in its palette");
                dst[0] = palette[index].r;
                dst[1] = palette[index].g;
                dst[2] = palette[index].b;
                break;
            }
            }
        }
    }
    if (info.hasAlpha && !sawAlpha) // alpha channel that is zero everywhere: a writer that never set it
        for (std::size_t i = 3; i < out.rgba.size(); i += 4)
            out.rgba[i] = 255;
    return out;
}
} // namespace bmp
