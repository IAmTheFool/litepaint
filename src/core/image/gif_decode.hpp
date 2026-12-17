#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "core/image/bmp_format.hpp"
#include "core/image/gif_lzw.hpp"
#include "core/image/raster_image.hpp"

// Reading a GIF: the first picture only (GIF87a and GIF89a), with a global or a local colour
// table, interlaced or not, and its transparent colour. Animation frames after the first, and
// every extension but the transparency, are skipped. The result is as large as the logical
// screen (or as the frame reaches, if that is more); what the frame does not cover and its
// transparent pixels have alpha 0, which opening a picture paints over the white page.
//
// All or nothing, like the BMP reader: the picture data must be complete and valid, every
// index must be in the palette, and memory is made only after a quick check that the data
// could really hold that many pixels (gif_lzw.hpp), so a tiny file cannot ask for a huge one.
namespace gif
{
inline bool looksLikeGif(std::span<const std::uint8_t> b)
{
    return b.size() >= 6 && b[0] == 'G' && b[1] == 'I' && b[2] == 'F' && b[3] == '8' && (b[4] == '7' || b[4] == '9') && b[5] == 'a';
}

namespace decode_detail
{
// Appends the data of the sub-blocks starting at `pos` (a size byte, that many bytes, ... and
// a zero size) to `into`, and moves `pos` past them. False when the file ends first.
inline bool readBlocks(std::span<const std::uint8_t> b, std::size_t& pos, std::vector<std::uint8_t>& into)
{
    while (true)
    {
        if (pos >= b.size())
            return false;
        const std::size_t n = b[pos++];
        if (n == 0)
            return true;
        if (b.size() - pos < n)
            return false;
        into.insert(into.end(), b.begin() + static_cast<std::ptrdiff_t>(pos), b.begin() + static_cast<std::ptrdiff_t>(pos + n));
        pos += n;
    }
}

// The row of the picture that the `k`-th stored row is, for an interlaced frame of `h` rows:
// every 8th row from 0, every 8th from 4, every 4th from 2, every 2nd from 1.
inline std::int64_t interlacedRow(std::int64_t k, std::int64_t h)
{
    std::int64_t pass1 = (h + 7) / 8, pass2 = (h + 3) / 8, pass3 = (h + 1) / 4;
    if (k < pass1)
        return k * 8;
    k -= pass1;
    if (k < pass2)
        return 4 + k * 8;
    k -= pass2;
    if (k < pass3)
        return 2 + k * 4;
    return 1 + (k - pass3) * 2;
}

inline bool readTable(std::span<const std::uint8_t> b, std::size_t& pos, std::size_t entries, std::vector<imgcolor::Rgb>& into)
{
    if (b.size() < pos || (b.size() - pos) / 3 < entries)
        return false;
    into.clear();
    for (std::size_t i = 0; i < entries; ++i, pos += 3)
        into.push_back({b[pos], b[pos + 1], b[pos + 2]});
    return true;
}
} // namespace decode_detail

// The picture in `b`, or nothing with the reason in `error`.
inline std::optional<RasterImage> decode(std::span<const std::uint8_t> b, std::string& error)
{
    using namespace decode_detail;
    error.clear();
    auto fail = [&error](const char* why) -> std::optional<RasterImage>
    {
        error = why;
        return std::nullopt;
    };
    if (!looksLikeGif(b))
        return fail("Not a GIF picture");
    if (b.size() < 13)
        return fail("The GIF file is cut off");
    const std::int64_t screenW = bmp::le16(b, 6), screenH = bmp::le16(b, 8);
    const unsigned screenFlags = b[10];
    std::size_t pos = 13;
    std::vector<imgcolor::Rgb> global;
    if ((screenFlags & 0x80) != 0 && !readTable(b, pos, std::size_t{2} << (screenFlags & 7), global))
        return fail("The GIF file is cut off");

    int transparent = -1;
    while (true) // the blocks before the first picture
    {
        if (pos >= b.size())
            return fail("The GIF file is cut off");
        const unsigned kind = b[pos++];
        if (kind == 0x21) // an extension: a label, then sub-blocks
        {
            if (pos >= b.size())
                return fail("The GIF file is cut off");
            const unsigned label = b[pos++];
            std::vector<std::uint8_t> body;
            if (!readBlocks(b, pos, body))
                return fail("The GIF file is cut off");
            if (label == 0xF9 && body.size() >= 4 && (body[0] & 1) != 0) // graphic control: the transparent colour
                transparent = body[3];
        }
        else if (kind == 0x2C)
            break;
        else if (kind == 0x3B)
            return fail("The GIF has no picture");
        else
            return fail("The GIF file is not valid");
    }

    // The image descriptor.
    if (b.size() - pos < 9)
        return fail("The GIF file is cut off");
    const std::int64_t left = bmp::le16(b, pos), top = bmp::le16(b, pos + 2);
    const std::int64_t fw = bmp::le16(b, pos + 4), fh = bmp::le16(b, pos + 6);
    const unsigned flags = b[pos + 8];
    pos += 9;
    const bool interlaced = (flags & 0x40) != 0;
    std::vector<imgcolor::Rgb> local;
    if ((flags & 0x80) != 0 && !readTable(b, pos, std::size_t{2} << (flags & 7), local))
        return fail("The GIF file is cut off");
    const std::vector<imgcolor::Rgb>& palette = (flags & 0x80) != 0 ? local : global;
    if (palette.empty())
        return fail("The GIF has no color table");
    if (fw <= 0 || fh <= 0)
        return fail("The GIF picture has no size");
    const std::int64_t canvasW = std::max(screenW, left + fw), canvasH = std::max(screenH, top + fh);
    if (canvasW * canvasH > bmp::kMaxPixels)
        return fail("The GIF picture is too big");

    if (pos >= b.size())
        return fail("The GIF file is cut off");
    const int minCodeSize = b[pos++];
    std::vector<std::uint8_t> data;
    if (!readBlocks(b, pos, data))
        return fail("The GIF file is cut off");
    std::vector<std::uint8_t> indices;
    if (!lzwDecode(data, minCodeSize, static_cast<std::size_t>(fw * fh), indices, error))
        return std::nullopt;

    RasterImage out;
    out.width = static_cast<int>(canvasW);
    out.height = static_cast<int>(canvasH);
    out.rgba.assign(static_cast<std::size_t>(canvasW * canvasH) * 4, 0);
    for (std::int64_t k = 0; k < fh; ++k)
    {
        const std::int64_t y = top + (interlaced ? interlacedRow(k, fh) : k);
        const std::uint8_t* src = indices.data() + static_cast<std::size_t>(k * fw);
        std::uint8_t* dst = out.rgba.data() + static_cast<std::size_t>(y * canvasW + left) * 4;
        for (std::int64_t x = 0; x < fw; ++x, dst += 4)
        {
            const unsigned index = src[x];
            if (index >= palette.size())
                return fail("The GIF has a color that is not in its palette");
            if (static_cast<int>(index) == transparent)
                continue; // stays alpha 0
            dst[0] = palette[index].r;
            dst[1] = palette[index].g;
            dst[2] = palette[index].b;
            dst[3] = 255;
        }
    }
    return out;
}
} // namespace gif
