#pragma once
#include <span>
#include <string>
#include <vector>
#include "core/image/bmp_decode.hpp"
#include "core/image/bmp_encode.hpp"
#include "core/image/gif_decode.hpp"
#include "core/image/gif_encode.hpp"
#include "core/image/image_codec.hpp"
#include "core/image/tiff_decode.hpp"
#include "core/image/tiff_encode.hpp"

// The picture formats LitePaint reads and writes itself, in front of the platform's codec.
// BMP, GIF and TIFF. A file is recognised from its bytes: a BMP, a GIF or a TIFF goes to the
// readers here, everything else (PNG, JPEG) to the platform codec.
// Writing goes by ImageFormat. Plain code with no liteui, so the routing is unit-tested with a
// fake platform codec. `base` must outlive this and be safe to use from a worker thread.
class BuiltinFormatsCodec final : public ImageCodec
{
public:
    explicit BuiltinFormatsCodec(const ImageCodec& base) : base_(base) {}

    std::optional<RasterImage> decode(std::span<const std::uint8_t> bytes, std::string& error) const override
    {
        if (bmp::looksLikeBmp(bytes))
            return bmp::decode(bytes, error);
        if (gif::looksLikeGif(bytes))
            return gif::decode(bytes, error);
        if (tiff::looksLikeTiff(bytes))
            return tiff::decode(bytes, error);
        return base_.decode(bytes, error);
    }

    bool encode(const RasterImage& image, ImageFormat format, int jpegQuality, std::vector<std::uint8_t>& out,
                std::string& error) const override
    {
        switch (format)
        {
        case ImageFormat::Bmp1: return bmp::encode(image, bmp::Depth::Mono1, out, error);
        case ImageFormat::Bmp4: return bmp::encode(image, bmp::Depth::Color4, out, error);
        case ImageFormat::Bmp8: return bmp::encode(image, bmp::Depth::Color8, out, error);
        case ImageFormat::Bmp24: return bmp::encode(image, bmp::Depth::True24, out, error);
        case ImageFormat::Gif: return gif::encode(image, out, error);
        case ImageFormat::Tiff: return tiff::encode(image, out, error);
        case ImageFormat::Png:
        case ImageFormat::Jpeg: break;
        }
        return base_.encode(image, format, jpegQuality, out, error);
    }

private:
    const ImageCodec& base_;
};
