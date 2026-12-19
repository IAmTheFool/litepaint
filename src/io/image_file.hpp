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
#include "core/image/save_settings.hpp"
#include "core/raster/bitmap.hpp"
#include "core/raster/blend.hpp"
#include "io/atomic_file.hpp"
#include "io/file_name.hpp"
#include "io/litepaint_import.hpp"

// Opening and saving the picture as a file. The bytes of a PNG or JPEG are made and
// read by the ImageCodec port (core/image/image_codec.hpp); this file reads and
// writes the file around them. Everything here is pure (no globals), so it runs on
// a worker thread; `codec` must be safe to use from there (liteui's is).
//
//   open  a PNG, JPEG, BMP, GIF or TIFF (recognised from its bytes, never from the file name), or an
//         old .litepaint file (its strokes are drawn onto a white page).
//   save  by the file name: a PNG; a JPEG for .jpg or .jpeg (at the quality of the SaveSettings); a
//         BMP for .bmp or .dib (of the SaveSettings' type: 24-bit by default, or 256 colours, 16
//         colours, monochrome); a GIF for .gif; a 24-bit TIFF for .tif or .tiff. Which names are
//         ones we write, and what Save As suggests, is below.
//
// Transparency: a PNG keeps its alpha on open and on save. Any other format (JPEG, BMP,
// GIF, TIFF) is painted over the white page on open (a GIF's or TIFF's transparent pixels come out
// white), and saving to one of them does the same first, so a transparent pixel is white, not black.
namespace imagefile
{
inline constexpr int kJpegQuality = SaveSettings::kDefaultJpegQuality;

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

// An OpenRaster file (.ora): the one format that keeps the layers (io/ora_file.hpp, io/picture_file.hpp).
inline bool isOra(const std::string& path) { return hasSuffix(path, ".ora"); }

// Jpeg for a name ending in .jpg or .jpeg, Bmp24 for .bmp or .dib, Gif for .gif, Tiff for .tif or
// .tiff (any case), Png for everything else.
inline ImageFormat formatForPath(const std::string& path)
{
    if (hasSuffix(path, ".jpg") || hasSuffix(path, ".jpeg"))
        return ImageFormat::Jpeg;
    if (hasSuffix(path, ".bmp") || hasSuffix(path, ".dib"))
        return ImageFormat::Bmp24;
    if (hasSuffix(path, ".gif"))
        return ImageFormat::Gif;
    if (hasSuffix(path, ".tif") || hasSuffix(path, ".tiff"))
        return ImageFormat::Tiff;
    return ImageFormat::Png;
}

// The extensions of the formats we write: a file with one of these names can be saved over
// without asking (Ctrl+S). Anything else (an old .litepaint file, a picture opened from a
// name like "photo.dat") is saved with Save As, which suggests a PNG name next to it: Save
// never writes a picture into a file of another kind.
inline bool canSaveTo(const std::string& path)
{
    for (const char* ext : {".png", ".jpg", ".jpeg", ".bmp", ".dib", ".gif", ".tif", ".tiff", ".ora"})
        if (hasSuffix(path, ext))
            return true;
    return false;
}

// What Save As should offer as the file name: the document's own name when it is one we write,
// the same name with .png in place of its extension when it is not (an old "drawing.litepaint"
// offers "drawing.png"), and "untitled.png" for a document that was never saved.
inline std::string suggestedSaveName(const std::string& currentPath)
{
    if (currentPath.empty())
        return "untitled.png";
    const std::string name = baseName(currentPath);
    if (canSaveTo(name))
        return name;
    const std::size_t dot = name.find_last_of('.');
    const std::string stem = dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
    return (stem.empty() ? std::string("untitled") : stem) + ".png";
}

// What Save As must ask after the file was picked: nothing, the JPEG quality, or the BMP type.
enum class SaveKind
{
    Direct,
    Jpeg,
    Bmp
};
inline SaveKind saveKindFor(const std::string& path)
{
    const ImageFormat f = formatForPath(path);
    return f == ImageFormat::Jpeg ? SaveKind::Jpeg : isBmp(f) ? SaveKind::Bmp : SaveKind::Direct;
}

// The picture painted over the white page: what a format without alpha gets.
inline Bitmap flattenedOnWhite(Bitmap bitmap)
{
    for (int y = 0; y < bitmap.height(); ++y)
        for (Rgba8 *p = bitmap.row(y), *e = p + bitmap.width(); p != e; ++p)
            if (p->a != 255)
                *p = raster::over(kPageColor, *p);
    return bitmap;
}

// The picture in the file at `path`, or nothing with the reason in `error`
// (missing, too big, not a picture, larger than the picture limit). A PNG keeps its alpha;
// every other format is flattened over the white page.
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
    return formatForPath(path) == ImageFormat::Png ? bitmap : flattenedOnWhite(std::move(bitmap));
}

// Writes the picture to `path` as a PNG, JPEG, BMP, GIF or TIFF (by the file name), atomically (see
// fileio::writeAtomically): the old file survives a failed save. False with the
// reason in `error` when it could not be done.
inline bool save(const Bitmap& bitmap, const std::string& path, const ImageCodec& codec, const SaveSettings& settings,
                 std::string& error)
{
    error.clear();
    std::vector<std::uint8_t> bytes;
    const ImageFormat format = settings.resolve(formatForPath(path));
    const RasterImage image = format != ImageFormat::Png && bitmap.hasTransparency() ? flattenedOnWhite(bitmap).toImage()
                                                                                    : bitmap.toImage();
    if (!codec.encode(image, format, settings.quality(), bytes, error))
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

// The same with the default settings (a 24-bit BMP, JPEG quality 90).
inline bool save(const Bitmap& bitmap, const std::string& path, const ImageCodec& codec, std::string& error)
{
    return save(bitmap, path, codec, SaveSettings{}, error);
}
} // namespace imagefile
