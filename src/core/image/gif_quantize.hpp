#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>
#include "core/image/image_color.hpp"
#include "core/image/raster_image.hpp"

// Turning a picture into at most 256 colours and one palette index per pixel, for a GIF.
// Pure (no liteui), deterministic: the same picture always gives the same palette and indices.
//
//   up to `maxColors` different colours: the palette is exactly those colours (in order of
//     first appearance), so a picture that fits loses nothing;
//   more: median cut. The colours are counted in 32768 bins (5 bits a channel); the bins are
//     split again and again, always the box with most pixels, along its widest channel, at
//     the middle of its pixels; each box becomes one palette colour, the average of the
//     pixels in it. Nothing is dithered (as in the BMP save types, D15).
//
// Transparent pixels are laid over white first (the picture is opaque, D5).
namespace gif
{
struct Quantized
{
    std::vector<imgcolor::Rgb> palette; // 1 to maxColors entries
    std::vector<std::uint8_t> indices;  // width * height, rows top to bottom
};

namespace quant_detail
{
inline imgcolor::Rgb flat(const std::uint8_t* p)
{
    const int a = p[3];
    return {static_cast<std::uint8_t>(imgcolor::overWhite(p[0], a)), static_cast<std::uint8_t>(imgcolor::overWhite(p[1], a)),
            static_cast<std::uint8_t>(imgcolor::overWhite(p[2], a))};
}
inline std::size_t binOf(const imgcolor::Rgb& c)
{
    return (static_cast<std::size_t>(c.r >> 3) << 10) | (static_cast<std::size_t>(c.g >> 3) << 5) | static_cast<std::size_t>(c.b >> 3);
}
inline int channelOf(std::size_t bin, int channel) // 0 red, 1 green, 2 blue: the 5-bit value
{
    return static_cast<int>((bin >> (10 - 5 * channel)) & 31u);
}

// The exact palette, when the picture has no more than `maxColors` colours. False otherwise.
inline bool exactPalette(const RasterImage& img, int maxColors, Quantized& q)
{
    constexpr unsigned kSlots = 1024; // more than 4 x 256, so probing stays short
    constexpr std::uint32_t kEmpty = 0xFFFFFFFFu;
    std::array<std::uint32_t, kSlots> keys;
    std::array<std::uint16_t, kSlots> where{};
    keys.fill(kEmpty);
    const std::size_t pixels = static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height);
    q.indices.assign(pixels, 0);
    for (std::size_t i = 0; i < pixels; ++i)
    {
        const imgcolor::Rgb c = flat(&img.rgba[i * 4]);
        const std::uint32_t key = (static_cast<std::uint32_t>(c.r) << 16) | (static_cast<std::uint32_t>(c.g) << 8) | c.b;
        unsigned h = (key * 2654435761u) >> 22;
        while (keys[h] != kEmpty && keys[h] != key)
            h = (h + 1) & (kSlots - 1);
        if (keys[h] == kEmpty)
        {
            if (static_cast<int>(q.palette.size()) >= maxColors)
                return false;
            keys[h] = key;
            where[h] = static_cast<std::uint16_t>(q.palette.size());
            q.palette.push_back(c);
        }
        q.indices[i] = static_cast<std::uint8_t>(where[h]);
    }
    return true;
}
} // namespace quant_detail

// `maxColors` is 2 to 256. The picture must be valid().
inline Quantized quantize(const RasterImage& img, int maxColors = 256)
{
    using namespace quant_detail;
    Quantized q;
    maxColors = std::clamp(maxColors, 2, 256);
    if (exactPalette(img, maxColors, q))
        return q;
    q = Quantized{};

    constexpr std::size_t kBins = 32768;
    const std::size_t pixels = static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height);
    std::vector<std::uint64_t> count(kBins, 0), sumR(kBins, 0), sumG(kBins, 0), sumB(kBins, 0);
    for (std::size_t i = 0; i < pixels; ++i)
    {
        const imgcolor::Rgb c = flat(&img.rgba[i * 4]);
        const std::size_t b = binOf(c);
        ++count[b];
        sumR[b] += c.r;
        sumG[b] += c.g;
        sumB[b] += c.b;
    }
    std::vector<std::size_t> bins; // the bins that have pixels
    for (std::size_t b = 0; b < kBins; ++b)
        if (count[b] != 0)
            bins.push_back(b);

    struct Box
    {
        std::size_t lo, hi; // a range of `bins`
        std::uint64_t pop;
    };
    std::vector<Box> boxes{{0, bins.size(), pixels}};
    while (static_cast<int>(boxes.size()) < maxColors)
    {
        std::size_t pick = boxes.size(); // the box with most pixels that can still be split
        for (std::size_t i = 0; i < boxes.size(); ++i)
            if (boxes[i].hi - boxes[i].lo >= 2 && (pick == boxes.size() || boxes[i].pop > boxes[pick].pop))
                pick = i;
        if (pick == boxes.size())
            break;
        const Box box = boxes[pick];
        int widest = 0, widestRange = -1;
        for (int ch = 0; ch < 3; ++ch)
        {
            int lo = 31, hi = 0;
            for (std::size_t i = box.lo; i < box.hi; ++i)
            {
                lo = std::min(lo, channelOf(bins[i], ch));
                hi = std::max(hi, channelOf(bins[i], ch));
            }
            if (hi - lo > widestRange)
            {
                widestRange = hi - lo;
                widest = ch;
            }
        }
        std::sort(bins.begin() + static_cast<std::ptrdiff_t>(box.lo), bins.begin() + static_cast<std::ptrdiff_t>(box.hi),
                  [widest](std::size_t a, std::size_t b)
                  {
                      const int ca = channelOf(a, widest), cb = channelOf(b, widest);
                      return ca != cb ? ca < cb : a < b;
                  });
        std::uint64_t seen = 0;
        std::size_t split = box.lo + 1;
        for (std::size_t i = box.lo; i + 1 < box.hi; ++i)
        {
            seen += count[bins[i]];
            split = i + 1;
            if (seen * 2 >= box.pop)
                break;
        }
        std::uint64_t lowPop = 0;
        for (std::size_t i = box.lo; i < split; ++i)
            lowPop += count[bins[i]];
        boxes[pick] = {box.lo, split, lowPop};
        boxes.push_back({split, box.hi, box.pop - lowPop});
    }

    std::vector<std::uint8_t> boxOfBin(kBins, 0);
    for (std::size_t k = 0; k < boxes.size(); ++k)
    {
        std::uint64_t r = 0, g = 0, b = 0;
        for (std::size_t i = boxes[k].lo; i < boxes[k].hi; ++i)
        {
            r += sumR[bins[i]];
            g += sumG[bins[i]];
            b += sumB[bins[i]];
            boxOfBin[bins[i]] = static_cast<std::uint8_t>(k);
        }
        const std::uint64_t n = boxes[k].pop;
        q.palette.push_back({static_cast<std::uint8_t>((r + n / 2) / n), static_cast<std::uint8_t>((g + n / 2) / n),
                             static_cast<std::uint8_t>((b + n / 2) / n)});
    }
    q.indices.resize(pixels);
    for (std::size_t i = 0; i < pixels; ++i)
        q.indices[i] = boxOfBin[binOf(flat(&img.rgba[i * 4]))];
    return q;
}
} // namespace gif
