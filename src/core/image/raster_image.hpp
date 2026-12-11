#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// A decoded picture as the ports hand it over: RGBA8, straight (not
// premultiplied) alpha, rows top to bottom with no padding. Plain data, so a
// codec, the clipboard and a test fake all speak the same thing.
//
// Phase 1's Bitmap (core/raster/) is the document's own pixel store; this is only
// the exchange shape at the edge, so the ports do not depend on the document.
struct RasterImage
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba; // width * height * 4 bytes

    // True when the size is positive and the byte count matches it exactly.
    bool valid() const
    {
        return width > 0 && height > 0 &&
               rgba.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    }
};
