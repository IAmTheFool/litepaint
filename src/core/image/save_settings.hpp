#pragma once
#include <algorithm>
#include <cmath>
#include "core/image/image_codec.hpp"

// How a picture is written when the file name alone does not say. The name decides the format
// (.png, .jpg, .bmp, .gif, .tif); these two settings decide the rest:
//
//   JPEG quality   1 to 100, how much detail is kept (Save As asks, Save reuses the last answer)
//   BMP type       Paint's four: 24-bit, 256 colours, 16 colours, monochrome (they share .bmp)
//
// Remembered for the session and read by every save (state/ui_state.hpp), so Ctrl+S does not
// ask again. Pure, no liteui: tested alone.
struct SaveSettings
{
    static constexpr int kDefaultJpegQuality = 90;
    static constexpr int kMinJpegQuality = 1;
    static constexpr int kMaxJpegQuality = 100;

    int jpegQuality = kDefaultJpegQuality;
    ImageFormat bmpFormat = ImageFormat::Bmp24;

    // The quality as the codec gets it: always 1 to 100, whatever was stored.
    int quality() const { return std::clamp(jpegQuality, kMinJpegQuality, kMaxJpegQuality); }

    // The BMP type as the codec gets it: always one of the four BMP formats.
    ImageFormat bmp() const { return isBmp(bmpFormat) ? bmpFormat : ImageFormat::Bmp24; }

    // The format to write for a file whose name says `byName`: a BMP name takes the chosen type.
    ImageFormat resolve(ImageFormat byName) const { return isBmp(byName) ? bmp() : byName; }

    bool operator==(const SaveSettings&) const = default;
};

// What the BMP type is called in the Save options.
inline const char* bmpTypeName(ImageFormat f)
{
    switch (f)
    {
    case ImageFormat::Bmp1: return "Monochrome";
    case ImageFormat::Bmp4: return "16 colors";
    case ImageFormat::Bmp8: return "256 colors";
    default: return "24-bit";
    }
}

// The quality slider: 0..1 <-> 1..100. The round trip is exact for every quality, and any
// position (even one outside 0..1) gives a valid quality.
inline float qualityToSlider(int quality)
{
    return static_cast<float>(std::clamp(quality, SaveSettings::kMinJpegQuality, SaveSettings::kMaxJpegQuality) - 1) / 99.0f;
}
inline int sliderToQuality(float t)
{
    if (!(t > 0.0f)) // also NaN
        return SaveSettings::kMinJpegQuality;
    if (t >= 1.0f)
        return SaveSettings::kMaxJpegQuality;
    return 1 + static_cast<int>(std::lround(t * 99.0f));
}
