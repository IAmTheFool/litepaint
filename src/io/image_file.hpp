#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include "core/document/artwork.hpp"
#include "core/image/image_codec.hpp"
#include "core/raster/bitmap.hpp"
#include "core/raster/blend.hpp"
#include "io/atomic_file.hpp"
#include "io/litepaint_import.hpp"

// Opening and saving the picture as a file. The bytes of a PNG or JPEG are made and
// read by the ImageCodec port (core/image/image_codec.hpp); this file reads and
// writes the file around them. Everything here is pure (no globals), so it runs on
// a worker thread; `codec` must be safe to use from there (liteui's is).
//
//   open  a PNG or JPEG (recognised from its bytes, never from the file name), or an
//         old .litepaint file (its strokes are drawn onto a white page).
//   save  a PNG, or a JPEG when the file name ends in .jpg or .jpeg.
//
// The picture is opaque (Decision D5): a picture with transparent pixels opens
// painted over the white page.
namespace imagefile
{
inline constexpr int kJpegQuality = 90;

// The biggest file opened, in bytes. (Bigger than any 8192 x 8192 PNG or JPEG could
// need, and keeps a mistaken pick of some huge file from filling memory.)
inline constexpr std::uintmax_t kMaxFileBytes = std::uintmax_t{1} << 30;

inline bool hasSuffix(const std::string& path, std::string_view suffix)
{
    if (path.size() < suffix.size())
        return false;
    for (std::size_t i = 0; i < suffix.size(); ++i)
    {
        const char c = path[path.size() - suffix.size() + i];
        if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != suffix[i])
            return false;
    }
    return true;
}

// Jpeg for a name ending in .jpg or .jpeg (any case), Png for everything else.
inline ImageFormat formatForPath(const std::string& path)
{
    return hasSuffix(path, ".jpg") || hasSuffix(path, ".jpeg") ? ImageFormat::Jpeg : ImageFormat::Png;
}

// The picture in the file at `path`, or nothing with the reason in `error`
// (missing, too big, not a picture, larger than the picture limit).
inline std::optional<Bitmap> open(const std::string& path, const ImageCodec& codec, std::string& error)
{
    error.clear();
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(path, ec);
    if (ec)
    {
        error = "The file cannot be read";
        return std::nullopt;
    }
    if (size > kMaxFileBytes)
    {
        error = "The file is too big";
        return std::nullopt;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        error = "The file cannot be read";
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty())
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!in)
    {
        error = "The file cannot be read";
        return std::nullopt;
    }

    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (litepaint::looksLikeLitepaint(text))
    {
        std::istringstream stream{std::string(text)};
        std::optional<litepaint::Loaded> loaded = litepaint::parse(stream);
        if (!loaded)
        {
            error = "Not a valid LitePaint file";
            return std::nullopt;
        }
        return litepaint::rasterize(*loaded);
    }

    std::optional<RasterImage> image = codec.decode(bytes, error);
    if (!image)
    {
        if (error.empty())
            error = "Not a picture LitePaint can open";
        return std::nullopt;
    }
    if (!image->valid())
    {
        error = "Not a picture LitePaint can open";
        return std::nullopt;
    }
    if (image->width > kMaxPageSize || image->height > kMaxPageSize)
    {
        error = "The picture is larger than " + std::to_string(kMaxPageSize) + " x " + std::to_string(kMaxPageSize) + " pixels";
        return std::nullopt;
    }
    Bitmap bitmap = Bitmap::fromImage(*image);
    // Transparent and translucent pixels are painted over the white page.
    for (int y = 0; y < bitmap.height(); ++y)
        for (Rgba8 *p = bitmap.row(y), *e = p + bitmap.width(); p != e; ++p)
            if (p->a != 255)
                *p = raster::over(kPageColor, *p);
    return bitmap;
}

// Writes the picture to `path` as a PNG or JPEG (by the file name), atomically (see
// fileio::writeAtomically): the old file survives a failed save. False with the
// reason in `error` when it could not be done.
inline bool save(const Bitmap& bitmap, const std::string& path, const ImageCodec& codec, std::string& error)
{
    error.clear();
    std::vector<std::uint8_t> bytes;
    if (!codec.encode(bitmap.toImage(), formatForPath(path), kJpegQuality, bytes, error))
    {
        if (error.empty())
            error = "The picture could not be encoded";
        return false;
    }
    if (!fileio::writeBytesAtomically(path, bytes))
    {
        error = "The file cannot be written";
        return false;
    }
    return true;
}
} // namespace imagefile
