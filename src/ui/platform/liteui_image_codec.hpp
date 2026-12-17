#pragma once
#include <cstddef>
#include <cstring>
#include "liteui.hpp"
#include "core/image/image_codec.hpp"

// The ImageCodec port, backed by liteui's PNG and JPEG codecs. Lives in ui/ because
// it is the one place besides app/ allowed to see liteui.hpp. Stateless. App puts it
// behind a BuiltinFormatsCodec, which takes the formats LitePaint handles itself (BMP, GIF, TIFF).
class LiteuiImageCodec final : public ImageCodec
{
public:
    std::optional<RasterImage> decode(std::span<const std::uint8_t> bytes, std::string& error) const override
    {
        error.clear();
        std::string why;
        std::optional<CanvasImage> img = liteui_image::decodeMemory(bytes.data(), bytes.size(), &why);
        if (!img || img->width <= 0 || img->height <= 0)
        {
            error = why.empty() ? "Not a PNG or JPEG picture" : why;
            return std::nullopt;
        }
        RasterImage out;
        out.width = img->width;
        out.height = img->height;
        out.rgba = std::move(img->pixels);
        if (!out.valid())
        {
            error = "The decoded picture has the wrong size";
            return std::nullopt;
        }
        return out;
    }

    bool encode(const RasterImage& image, ImageFormat format, int jpegQuality,
                std::vector<std::uint8_t>& out, std::string& error) const override
    {
        error.clear();
        if (format != ImageFormat::Png && format != ImageFormat::Jpeg) // BMP and the rest are not liteui's
        {
            error = "This codec writes only PNG and JPEG";
            return false;
        }
        if (!image.valid())
        {
            error = "The picture is empty";
            return false;
        }
        ImageBuffer buf;
        buf.width = static_cast<std::uint32_t>(image.width);
        buf.height = static_cast<std::uint32_t>(image.height);
        buf.rowStride = static_cast<std::size_t>(image.width) * 4;
        buf.format = PixelFormat::RGBA8_UNORM;
        buf.pixels.resize(image.rgba.size());
        std::memcpy(buf.pixels.data(), image.rgba.data(), image.rgba.size());

        std::vector<std::uint8_t> bytes;
        std::string why;
        const bool ok = format == ImageFormat::Png
                            ? liteui_image::encodePngMemory(bytes, buf, &why)
                            : liteui_image::encodeJpegMemory(bytes, buf, jpegQuality, &why);
        if (!ok || bytes.empty())
        {
            error = why.empty() ? "The picture could not be encoded" : why;
            return false;
        }
        out = std::move(bytes);
        return true;
    }
};
