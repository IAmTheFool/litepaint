#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "core/image/bmp_format.hpp"
#include "core/image/gif_lzw.hpp"
#include "core/image/gif_quantize.hpp"
#include "core/image/raster_image.hpp"

// Writing a GIF: one frame, GIF89a, a global colour table of up to 256 colours (the picture
// as it is when it has that few, otherwise median cut: gif_quantize.hpp), no transparency,
// no interlacing, LZW data in sub-blocks of 255 bytes. Pure, no liteui.
namespace gif
{
inline constexpr int kMaxSide = 65535; // a GIF stores its size in 16 bits

// Replaces `out` with the file. False with the reason in `error` (and `out` untouched) for an
// empty picture or one over 65535 pixels a side.
inline bool encode(const RasterImage& image, std::vector<std::uint8_t>& out, std::string& error)
{
    error.clear();
    if (!image.valid())
    {
        error = "The picture is empty";
        return false;
    }
    if (image.width > kMaxSide || image.height > kMaxSide)
    {
        error = "The picture is too big for a GIF file";
        return false;
    }
    const Quantized q = quantize(image);

    int tableBits = 1; // the table has 1 << tableBits entries: at least 2, a power of two
    while ((std::size_t{1} << tableBits) < q.palette.size())
        ++tableBits;
    const int minCodeSize = tableBits < 2 ? 2 : tableBits;

    std::vector<std::uint8_t> b{'G', 'I', 'F', '8', '9', 'a'};
    bmp::put16(b, static_cast<std::uint32_t>(image.width));
    bmp::put16(b, static_cast<std::uint32_t>(image.height));
    b.push_back(static_cast<std::uint8_t>(0x80 | (7 << 4) | (tableBits - 1))); // global table, 8 bits of colour
    b.push_back(0);                                                             // background colour index
    b.push_back(0);                                                             // pixel aspect ratio
    for (unsigned i = 0; i < (1u << tableBits); ++i)
    {
        const imgcolor::Rgb c = i < q.palette.size() ? q.palette[i] : imgcolor::Rgb{};
        b.push_back(c.r);
        b.push_back(c.g);
        b.push_back(c.b);
    }

    b.push_back(0x2C); // the image: all of the screen, no local table, not interlaced
    bmp::put16(b, 0);
    bmp::put16(b, 0);
    bmp::put16(b, static_cast<std::uint32_t>(image.width));
    bmp::put16(b, static_cast<std::uint32_t>(image.height));
    b.push_back(0);
    b.push_back(static_cast<std::uint8_t>(minCodeSize));
    const std::vector<std::uint8_t> data = lzwEncode(q.indices, minCodeSize);
    for (std::size_t at = 0; at < data.size(); at += 255)
    {
        const std::size_t n = data.size() - at < 255 ? data.size() - at : 255;
        b.push_back(static_cast<std::uint8_t>(n));
        b.insert(b.end(), data.begin() + static_cast<std::ptrdiff_t>(at), data.begin() + static_cast<std::ptrdiff_t>(at + n));
    }
    b.push_back(0);    // end of the data
    b.push_back(0x3B); // trailer
    out = std::move(b);
    return true;
}
} // namespace gif
