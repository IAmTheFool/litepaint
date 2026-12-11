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
// into AppState::ports; the unit tests install a fake. Until something is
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
};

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
