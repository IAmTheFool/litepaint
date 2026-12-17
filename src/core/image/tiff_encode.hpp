#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "core/image/bmp_format.hpp"
#include "core/image/raster_image.hpp"
#include "core/image/tiff_format.hpp"

// Writing a TIFF: baseline, little-endian, uncompressed 24-bit RGB (8 bits for each of red,
// green and blue, chunky), one IFD, the pixels in strips of about 64 KB, 72 dpi. Transparent
// pixels go over white (the picture is opaque, D5). Pure, no liteui.
//
// The file is: the 8-byte header, the IFD (12 entries, in tag order, as the specification
// asks), the values that do not fit in an entry (bits per sample, the two resolutions, and
// the strip tables when there is more than one strip), then the strips.
namespace tiff
{
// Replaces `out` with the file. False with the reason in `error` (and `out` untouched) for
// an empty picture or a file past the 4 GB a TIFF can address.
inline bool encode(const RasterImage& image, std::vector<std::uint8_t>& out, std::string& error)
{
    error.clear();
    if (!image.valid())
    {
        error = "The picture is empty";
        return false;
    }
    const std::int64_t w = image.width, h = image.height;
    const std::int64_t rowBytes = w * 3;
    const std::int64_t rowsPerStrip = std::clamp<std::int64_t>(65536 / rowBytes, 1, h);
    const std::int64_t strips = (h + rowsPerStrip - 1) / rowsPerStrip;

    constexpr std::int64_t kEntries = 12;
    const std::int64_t ifdAt = 8;
    const std::int64_t ifdEnd = ifdAt + 2 + kEntries * 12 + 4;
    const std::int64_t bitsAt = ifdEnd;       // three shorts
    const std::int64_t xresAt = bitsAt + 6;   // a rational each
    const std::int64_t yresAt = xresAt + 8;
    const std::int64_t tablesAt = yresAt + 8; // strip offsets, then byte counts, when strips > 1
    const std::int64_t tablesEnd = strips > 1 ? tablesAt + strips * 8 : tablesAt;
    const std::int64_t dataAt = tablesEnd + (tablesEnd & 1); // on a word boundary
    const std::int64_t total = dataAt + rowBytes * h;
    if (total > 0xFFFFFFFFLL)
    {
        error = "The picture is too big for a TIFF file";
        return false;
    }

    std::vector<std::uint8_t> b{'I', 'I', 42, 0};
    bmp::put32(b, static_cast<std::uint32_t>(ifdAt));
    b.reserve(static_cast<std::size_t>(total));
    bmp::put16(b, kEntries);
    auto entry = [&b](Tag tag, Type type, std::uint32_t count, std::uint32_t value)
    {
        bmp::put16(b, tag);
        bmp::put16(b, type);
        bmp::put32(b, count);
        if (type == Short && count == 1)
        {
            bmp::put16(b, value); // a short sits at the start of the 4-byte value field
            bmp::put16(b, 0);
        }
        else
            bmp::put32(b, value);
    };
    entry(ImageWidth, Long, 1, static_cast<std::uint32_t>(w));
    entry(ImageLength, Long, 1, static_cast<std::uint32_t>(h));
    entry(BitsPerSample, Short, 3, static_cast<std::uint32_t>(bitsAt));
    entry(Compression, Short, 1, 1);
    entry(Photometric, Short, 1, 2); // RGB
    entry(StripOffsets, Long, static_cast<std::uint32_t>(strips),
          static_cast<std::uint32_t>(strips > 1 ? tablesAt : dataAt));
    entry(SamplesPerPixel, Short, 1, 3);
    entry(RowsPerStrip, Long, 1, static_cast<std::uint32_t>(rowsPerStrip));
    entry(StripByteCounts, Long, static_cast<std::uint32_t>(strips),
          static_cast<std::uint32_t>(strips > 1 ? tablesAt + strips * 4 : rowBytes * h));
    entry(XResolution, Rational, 1, static_cast<std::uint32_t>(xresAt));
    entry(YResolution, Rational, 1, static_cast<std::uint32_t>(yresAt));
    entry(ResolutionUnit, Short, 1, 2); // inches
    bmp::put32(b, 0);                   // no next IFD

    for (int i = 0; i < 3; ++i)
        bmp::put16(b, 8);
    for (int i = 0; i < 2; ++i)
    {
        bmp::put32(b, 72);
        bmp::put32(b, 1);
    }
    if (strips > 1)
    {
        for (std::int64_t s = 0; s < strips; ++s)
            bmp::put32(b, static_cast<std::uint32_t>(dataAt + s * rowsPerStrip * rowBytes));
        for (std::int64_t s = 0; s < strips; ++s)
            bmp::put32(b, static_cast<std::uint32_t>(std::min(rowsPerStrip, h - s * rowsPerStrip) * rowBytes));
    }
    b.resize(static_cast<std::size_t>(dataAt), 0); // the padding byte, if any

    const std::uint8_t* px = image.rgba.data();
    for (std::int64_t i = 0; i < w * h; ++i, px += 4)
    {
        const int a = px[3];
        b.push_back(static_cast<std::uint8_t>(imgcolor::overWhite(px[0], a)));
        b.push_back(static_cast<std::uint8_t>(imgcolor::overWhite(px[1], a)));
        b.push_back(static_cast<std::uint8_t>(imgcolor::overWhite(px[2], a)));
    }
    out = std::move(b);
    return true;
}
} // namespace tiff
