#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "core/image/raster_image.hpp"

// Port: turning a picture into file bytes and back. core/ and io/ cannot include
// liteui, but liteui owns the PNG and JPEG codecs, so they ask this interface
// instead. App installs the liteui implementation (ui/platform/liteui_image_codec.hpp)
// into AppState::ports (inside a BuiltinFormatsCodec, which reads and writes BMP itself:
// core/image/builtin_formats_codec.hpp); the unit tests install a fake. Until something is
// installed the null codec below refuses everything, so a caller never meets a
// null pointer.
//
// Bytes, not paths: reading and writing the file (atomically) is io/'s job, and
// decoding what was read is this port's. Both calls run on the calling thread
// and may be slow; a worker calls them, never the UI thread for a big picture.

enum class ImageFormat : std::uint8_t
{
    Png,
    Jpeg,
    // BMP in Paint's four Save As depths: monochrome, 16 colors, 256 colors, 24 bits.
    Bmp1,
    Bmp4,
    Bmp8,
    Bmp24,
    Gif,  // one frame, up to 256 colours (median cut when there are more)
    Tiff, // baseline uncompressed 24-bit RGB
};

inline bool isBmp(ImageFormat f)
{
    return f == ImageFormat::Bmp1 || f == ImageFormat::Bmp4 || f == ImageFormat::Bmp8 || f == ImageFormat::Bmp24;
}

class ImageCodec
{
public:
    virtual ~ImageCodec() = default;

    // The format is recognised from the bytes, never from a file name. On failure
    // returns nullopt and puts the reason in `error`; on success `error` is cleared.
    virtual std::optional<RasterImage> decode(std::span<const std::uint8_t> bytes, std::string& error) const = 0;

    // Replaces `out` with the encoded file. `jpegQuality` (1 to 100) is used only
    // for Jpeg. Returns false and fills `error` on failure, leaving `out` as it was.
    virtual bool encode(const RasterImage& image, ImageFormat format, int jpegQuality,
                        std::vector<std::uint8_t>& out, std::string& error) const = 0;
};

// What AppState holds until the App installs a real codec.
class NullImageCodec final : public ImageCodec
{
public:
    std::optional<RasterImage> decode(std::span<const std::uint8_t>, std::string& error) const override
    {
        error = "No image codec is installed";
        return std::nullopt;
    }
    bool encode(const RasterImage&, ImageFormat, int, std::vector<std::uint8_t>&, std::string& error) const override
    {
        error = "No image codec is installed";
        return false;
    }
};
