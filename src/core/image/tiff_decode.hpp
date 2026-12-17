#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "core/image/bmp_format.hpp"
#include "core/image/raster_image.hpp"
#include "core/image/tiff_format.hpp"

// Reading a TIFF: the first IFD of a baseline, uncompressed file, in either byte order.
//
//   colour   RGB (8 or 16 bits a sample), grey (1, 2, 4, 8, 16), black-is-zero or white-is-zero,
//            and palette (1, 2, 4, 8 bits, with its colour map); with an alpha channel when
//            ExtraSamples says so (associated alpha is undone, so the result is straight alpha);
//   layout   chunky strips, any rows per strip; Orientation 1 to 8 is applied.
//   refused  compression (LZW, PackBits, JPEG, ...), tiles, planar storage, BigTIFF, CMYK / YCbCr /
//            Lab, floating-point and signed samples, FillOrder 2: each with its own message.
//
// All or nothing, like the BMP and GIF readers: every strip is proven to be inside the file before
// any memory is made for pixels, so a header cannot ask for more than the file holds and the pixel
// limit allows (uncompressed data cannot be a "bomb": what it claims must really be there), and
// nothing reads past the input.
namespace tiff
{
namespace decode_detail
{
struct Layout
{
    std::int64_t w = 0, h = 0, rowsPerStrip = 0;
    unsigned photometric = 0, bits = 1, spp = 1, orientation = 1;
    int alpha = 0; // 0 none, 1 associated (premultiplied), 2 unassociated
    std::size_t rowBytes = 0;
    std::vector<std::uint32_t> colorMap; // 3 * 2^bits entries, for palette pictures
};

// One sample of the pixel at column `x`, as a byte (16-bit samples keep their high byte, samples
// of fewer bits are stretched to 0..255), from a row of chunky data.
inline unsigned sample(const Reader& r, const Layout& L, const std::uint8_t* row, std::int64_t x, unsigned k)
{
    const std::size_t i = static_cast<std::size_t>(x) * L.spp + k;
    if (L.bits == 8)
        return row[i];
    if (L.bits == 16)
        return r.little ? row[i * 2 + 1] : row[i * 2];
    const std::size_t bitAt = static_cast<std::size_t>(x) * L.bits; // 1, 2 and 4 bits: one sample per pixel
    const unsigned raw = (row[bitAt >> 3] >> (8 - L.bits - (bitAt & 7))) & ((1u << L.bits) - 1u);
    return raw;
}

// Where stored pixel (x, y) goes after Orientation (TIFF 6.0 values 1 to 8), in a picture of
// w x h stored pixels. Values 5 to 8 turn the picture, so the result is h x w.
inline void oriented(unsigned o, std::int64_t w, std::int64_t h, std::int64_t x, std::int64_t y, std::int64_t& X,
                     std::int64_t& Y)
{
    switch (o)
    {
    case 2: X = w - 1 - x; Y = y; break;
    case 3: X = w - 1 - x; Y = h - 1 - y; break;
    case 4: X = x; Y = h - 1 - y; break;
    case 5: X = y; Y = x; break;
    case 6: X = h - 1 - y; Y = x; break;
    case 7: X = h - 1 - y; Y = w - 1 - x; break;
    case 8: X = y; Y = w - 1 - x; break;
    default: X = x; Y = y; break;
    }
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
    if (!looksLikeTiff(b))
        return fail("Not a TIFF picture");
    if (b.size() < 8)
        return fail("The TIFF file is cut off");
    Reader r{b, b[0] == 'I'};
    const std::uint32_t version = r.u16(2);
    if (version == 43)
        return fail("BigTIFF files are not supported");
    std::vector<Entry> entries;
    if (!readIfd(r, r.u32(4), entries))
        return fail("The TIFF file is cut off");

    // A single number from a short or long entry, or `fallback` when the tag is missing.
    std::vector<std::uint32_t> v;
    bool bad = false;
    auto one = [&](std::uint16_t tag, std::uint32_t fallback)
    {
        const Entry* e = find(entries, tag);
        if (e == nullptr)
            return fallback;
        if (!values(r, *e, v) || v.empty())
        {
            bad = true;
            return fallback;
        }
        return v[0];
    };

    Layout L;
    L.w = one(ImageWidth, 0);
    L.h = one(ImageLength, 0);
    L.photometric = one(Photometric, 99);
    L.spp = one(SamplesPerPixel, 1);
    L.orientation = one(Orientation, 1);
    const std::uint32_t compression = one(Compression, 1), planar = one(PlanarConfig, 1), fillOrder = one(FillOrder, 1),
                        sampleFormat = one(SampleFormat, 1), rowsPerStrip = one(RowsPerStrip, 0xFFFFFFFFu);
    if (bad)
        return fail("The TIFF file is not valid");
    if (find(entries, TileWidth) != nullptr)
        return fail("Tiled TIFF files are not supported");
    if (compression != 1)
        return fail("Compressed TIFF files are not supported");
    if (planar != 1)
        return fail("TIFF files with separate color planes are not supported");
    if (fillOrder != 1)
        return fail("This TIFF bit order is not supported");
    if (sampleFormat != 1)
        return fail("TIFF files with signed or floating-point samples are not supported");
    if (L.photometric != 0 && L.photometric != 1 && L.photometric != 2 && L.photometric != 3)
        return fail("This TIFF color model is not supported");
    if (L.orientation < 1 || L.orientation > 8)
        L.orientation = 1;

    // Bits a sample: one number for every sample.
    if (const Entry* e = find(entries, BitsPerSample))
    {
        if (!values(r, *e, v) || v.size() < L.spp)
            return fail("The TIFF file is not valid");
        L.bits = v[0];
        for (std::uint32_t i = 0; i < L.spp; ++i)
            if (v[i] != L.bits)
                return fail("TIFF samples of different sizes are not supported");
    }
    const bool gray = L.photometric <= 1, palette = L.photometric == 3;
    const unsigned colors = (gray || palette) ? 1u : 3u;
    if (L.spp < colors || L.spp > colors + 1 || (colors == 1 && L.spp == 2 && palette))
        return fail("This TIFF has a number of samples that is not supported");
    const bool packed = L.bits == 1 || L.bits == 2 || L.bits == 4;
    if ((L.bits != 8 && L.bits != 16 && !packed) || (packed && (colors != 1 || L.spp != 1)) ||
        (palette && L.bits > 8) || (L.bits == 16 && palette))
        return fail("This TIFF sample size is not supported");
    if (L.spp > colors) // an extra sample: alpha, when it says so
    {
        if (const Entry* e = find(entries, ExtraSamples))
            if (values(r, *e, v) && !v.empty() && (v[0] == 1 || v[0] == 2))
                L.alpha = static_cast<int>(v[0]);
    }
    if (palette)
    {
        const Entry* e = find(entries, ColorMap);
        if (e == nullptr || !values(r, *e, L.colorMap) || L.colorMap.size() != (std::size_t{3} << L.bits))
            return fail("The TIFF color map is missing or wrong");
    }

    if (L.w <= 0 || L.h <= 0)
        return fail("The TIFF picture has no size");
    if (L.w > bmp::kMaxPixels || L.h > bmp::kMaxPixels || L.w * L.h > bmp::kMaxPixels)
        return fail("The TIFF picture is too big");
    if (rowsPerStrip == 0)
        return fail("The TIFF file is not valid");
    L.rowsPerStrip = std::min<std::int64_t>(rowsPerStrip, L.h);
    L.rowBytes = (static_cast<std::size_t>(L.w) * L.spp * L.bits + 7) / 8;

    // The strips: every one must lie inside the file before any pixel is made.
    std::vector<std::uint32_t> offsets, counts;
    const Entry *eo = find(entries, StripOffsets), *ec = find(entries, StripByteCounts);
    if (eo == nullptr || ec == nullptr || !values(r, *eo, offsets) || !values(r, *ec, counts))
        return fail("The TIFF file has no picture data");
    const std::int64_t strips = (L.h + L.rowsPerStrip - 1) / L.rowsPerStrip;
    if (static_cast<std::int64_t>(offsets.size()) < strips || static_cast<std::int64_t>(counts.size()) < strips)
        return fail("The TIFF file is cut off");
    for (std::int64_t s = 0; s < strips; ++s)
    {
        const std::int64_t first = s * L.rowsPerStrip, rows = std::min(L.rowsPerStrip, L.h - first);
        const std::uint64_t need = static_cast<std::uint64_t>(rows) * L.rowBytes;
        const std::size_t i = static_cast<std::size_t>(s);
        if (counts[i] < need || offsets[i] > b.size() || b.size() - offsets[i] < need)
            return fail("The TIFF file is cut off");
    }

    RasterImage out;
    const bool turned = L.orientation >= 5;
    out.width = static_cast<int>(turned ? L.h : L.w);
    out.height = static_cast<int>(turned ? L.w : L.h);
    out.rgba.assign(static_cast<std::size_t>(L.w * L.h) * 4, 255);
    const unsigned top = (1u << std::min(L.bits, 8u)) - 1u; // the largest value of a packed sample
    for (std::int64_t y = 0; y < L.h; ++y)
    {
        // The strips are proven to be in the file, so this row is too.
        const std::uint8_t* row = b.data() + offsets[static_cast<std::size_t>(y / L.rowsPerStrip)] +
                                  static_cast<std::size_t>(y % L.rowsPerStrip) * L.rowBytes;
        for (std::int64_t x = 0; x < L.w; ++x)
        {
            unsigned c[3], a = 255;
            if (colors == 3)
                for (unsigned k = 0; k < 3; ++k)
                    c[k] = sample(r, L, row, x, k);
            else
            {
                unsigned g = sample(r, L, row, x, 0);
                if (palette)
                {
                    const std::size_t n = std::size_t{1} << L.bits;
                    c[0] = L.colorMap[g] >> 8;
                    c[1] = L.colorMap[n + g] >> 8;
                    c[2] = L.colorMap[2 * n + g] >> 8;
                }
                else
                {
                    if (packed)
                        g = g * 255 / top;
                    if (L.photometric == 0) // white is zero
                        g = 255 - g;
                    c[0] = c[1] = c[2] = g;
                }
            }
            if (L.alpha != 0)
            {
                a = sample(r, L, row, x, colors);
                if (L.alpha == 1) // premultiplied: back to straight
                    for (unsigned& ch : c)
                        ch = a == 0 ? 0 : std::min(255u, (ch * 255 + a / 2) / a);
            }
            std::int64_t X = x, Y = y;
            oriented(L.orientation, L.w, L.h, x, y, X, Y);
            std::uint8_t* dst = out.rgba.data() + static_cast<std::size_t>(Y * out.width + X) * 4;
            dst[0] = static_cast<std::uint8_t>(std::min(255u, c[0]));
            dst[1] = static_cast<std::uint8_t>(std::min(255u, c[1]));
            dst[2] = static_cast<std::uint8_t>(std::min(255u, c[2]));
            dst[3] = static_cast<std::uint8_t>(a);
        }
    }
    return out;
}
} // namespace tiff
