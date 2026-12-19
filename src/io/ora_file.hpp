#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include "core/document/artwork_snapshot.hpp"
#include "core/document/page_limits.hpp"
#include "core/document/resize_skew.hpp"
#include "core/image/image_codec.hpp"
#include "io/atomic_file.hpp"
#include "io/ora_xml.hpp"
#include "io/zip.hpp"

// OpenRaster (.ora, https://www.openraster.org): the one format that keeps the layers.
// A zip file with
//   mimetype                  "image/openraster", first and stored
//   stack.xml                 the image size and the layers, TOP layer first
//   data/layerN.png           one PNG per layer, the size of the layer
//   mergedimage.png           the picture as seen
//   Thumbnails/thumbnail.png  at most 256 x 256
// The PNGs are made and read by the ImageCodec port, so this file needs no image code of its own.
//
// Written: every layer as a full-size PNG at (0, 0), its name, visibility, opacity (0 to 1) and
// composite-op svg:src-over. Read: the same, plus layers placed at an x and y (cut to the image), hidden
// layers, and a stack of layers inside stacks (read in document order; the stacks' own offsets, opacity and
// blend modes are ignored). Other blend modes are read as normal. A layer without a src (a text layer) is
// skipped. Everything is checked: sizes, the layer count (kMaxLayers), the picture limit, entry sizes.
// Pure, no globals: safe on a worker thread.
namespace ora
{

inline constexpr const char* kMimeType = "image/openraster";
inline constexpr std::size_t kMaxStackBytes = 4u << 20;
inline constexpr std::size_t kMaxEntryBytes = std::size_t{1} << 29; // 512 MiB: a PNG of the largest layer is far smaller
inline constexpr int kThumbnailSize = 256;

// ---- writing ----

inline bool encodePng(const Bitmap& b, const ImageCodec& codec, std::vector<std::uint8_t>& out, std::string& error)
{
    if (codec.encode(b.toImage(), ImageFormat::Png, 90, out, error))
        return true;
    if (error.empty())
        error = "The picture could not be encoded";
    return false;
}

// The file's bytes. `snap.layers` is used when it holds the layers, else the picture as seen is one layer.
inline std::optional<std::vector<std::uint8_t>> encode(const ArtworkSnapshot& snap, const ImageCodec& codec, std::string& error)
{
    error.clear();
    std::vector<Layer> single;
    if (snap.layers.empty())
        single.push_back(Layer{snap.bitmap, "Background"});
    const std::vector<Layer>& layers = snap.layers.empty() ? single : snap.layers;
    if (layers.empty() || layers.front().bitmap.empty())
    {
        error = "There is nothing to save";
        return std::nullopt;
    }
    const int w = layers.front().bitmap.width(), h = layers.front().bitmap.height();

    zip::Writer zw;
    std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<image w=\"" + std::to_string(w) + "\" h=\"" + std::to_string(h) +
                      "\" version=\"0.0.3\">\n <stack>\n";
    std::vector<std::vector<std::uint8_t>> pngs;
    for (std::size_t k = 0; k < layers.size(); ++k)
    {
        const Layer& l = layers[layers.size() - 1 - k]; // the stack lists the top layer first
        std::vector<std::uint8_t> png;
        if (!encodePng(l.bitmap, codec, png, error))
            return std::nullopt;
        const std::string src = "data/layer" + std::to_string(k) + ".png";
        xml += "  <layer name=\"" + escapeXml(l.name) + "\" src=\"" + src + "\" visibility=\"" + (l.visible ? "visible" : "hidden") +
               "\" opacity=\"" + opacityText(l.opacity) + "\" x=\"0\" y=\"0\" composite-op=\"svg:src-over\"/>\n";
        pngs.push_back(std::move(png));
    }
    xml += " </stack>\n</image>\n";

    bool ok = zw.add("mimetype", std::string(kMimeType)) && zw.add("stack.xml", xml);
    for (std::size_t k = 0; ok && k < pngs.size(); ++k)
        ok = zw.add("data/layer" + std::to_string(k) + ".png", pngs[k]);
    pngs.clear();

    const Bitmap& flat = snap.bitmap;
    std::vector<std::uint8_t> merged, thumb;
    if (ok && !flat.empty())
    {
        ok = encodePng(flat, codec, merged, error);
        if (ok)
        {
            const double scale = std::min(1.0, static_cast<double>(kThumbnailSize) / std::max(w, h));
            const int tw = std::max(1, static_cast<int>(w * scale)), th = std::max(1, static_cast<int>(h * scale));
            ok = encodePng(scale < 1.0 ? resized(flat, tw, th) : flat, codec, thumb, error);
        }
        ok = ok && zw.add("mergedimage.png", merged) && zw.add("Thumbnails/thumbnail.png", thumb);
    }
    if (!ok)
    {
        if (error.empty())
            error = "The picture is too big for this file type";
        return std::nullopt;
    }
    std::optional<std::vector<std::uint8_t>> file = zw.finish();
    if (!file)
        error = "The picture is too big for this file type";
    return file;
}

inline bool save(const ArtworkSnapshot& snap, const std::string& path, const ImageCodec& codec, std::string& error)
{
    const std::optional<std::vector<std::uint8_t>> bytes = encode(snap, codec, error);
    if (!bytes)
        return false;
    if (!fileio::writeBytesAtomically(path, *bytes))
    {
        error = "The file cannot be written";
        return false;
    }
    return true;
}

// ---- reading ----

// The layers of the OpenRaster file in `bytes`, bottom first, all the size of the image; or nothing with the
// reason in `error`.
inline std::optional<std::vector<Layer>> decode(std::span<const std::uint8_t> bytes, const ImageCodec& codec, std::string& error)
{
    error.clear();
    zip::Reader zr;
    if (!zr.open(bytes, error))
        return std::nullopt;
    if (zr.has("mimetype"))
    {
        const auto mime = zr.read("mimetype", 256, error);
        if (!mime || std::string(mime->begin(), mime->end()).rfind(kMimeType, 0) != 0)
        {
            error = "Not an OpenRaster file";
            return std::nullopt;
        }
    }
    const auto stack = zr.read("stack.xml", kMaxStackBytes, error);
    if (!stack)
        return std::nullopt;
    const std::vector<detail::Tag> tags = detail::tags(std::string(stack->begin(), stack->end()));

    int width = 0, height = 0;
    struct Entry
    {
        std::string src, name;
        bool visible = true;
        std::uint8_t opacity = 255;
        int x = 0, y = 0;
    };
    std::vector<Entry> entries; // top first, as in the file
    for (const detail::Tag& t : tags)
    {
        if (t.name == "image")
        {
            width = detail::parseInt(t.get("w")).value_or(0);
            height = detail::parseInt(t.get("h")).value_or(0);
        }
        else if (t.name == "layer")
        {
            const std::string* src = t.get("src");
            if (!src || src->empty())
                continue; // a text layer, say
            Entry e;
            e.src = *src;
            if (const std::string* n = t.get("name"))
                e.name = *n;
            if (const std::string* v = t.get("visibility"))
                e.visible = *v != "hidden";
            if (const std::string* o = t.get("opacity"))
                e.opacity = parseOpacity(*o).value_or(255);
            e.x = detail::parseInt(t.get("x")).value_or(0);
            e.y = detail::parseInt(t.get("y")).value_or(0);
            entries.push_back(std::move(e));
        }
    }
    if (entries.empty())
    {
        error = "The file has no layers";
        return std::nullopt;
    }
    if (entries.size() > kMaxLayers)
    {
        error = "The file has more than " + std::to_string(kMaxLayers) + " layers";
        return std::nullopt;
    }

    std::vector<Layer> layers;
    std::vector<Bitmap> decoded;
    for (std::size_t k = entries.size(); k-- > 0;) // bottom first
    {
        const Entry& e = entries[k];
        const auto png = zr.read(e.src, kMaxEntryBytes, error);
        if (!png)
            return std::nullopt;
        std::optional<RasterImage> image = codec.decode(*png, error);
        if (!image || !image->valid())
        {
            if (error.empty())
                error = "A layer of the file is not a picture";
            return std::nullopt;
        }
        if (image->width > kMaxPageSize || image->height > kMaxPageSize)
        {
            error = "The picture is larger than " + std::to_string(kMaxPageSize) + " x " + std::to_string(kMaxPageSize) + " pixels";
            return std::nullopt;
        }
        decoded.push_back(Bitmap::fromImage(*image));
    }
    if (width < 1 || height < 1 || width > kMaxPageSize || height > kMaxPageSize)
    {
        width = decoded.front().width(); // a file without a size: the bottom layer's
        height = decoded.front().height();
    }
    for (std::size_t i = 0; i < decoded.size(); ++i)
    {
        const Entry& e = entries[entries.size() - 1 - i];
        Layer l;
        if (decoded[i].width() == width && decoded[i].height() == height && e.x == 0 && e.y == 0)
            l.bitmap = std::move(decoded[i]);
        else
        {
            l.bitmap = Bitmap(width, height, Rgba8{0, 0, 0, 0});
            l.bitmap.blit(decoded[i], e.x, e.y); // cut to the image
        }
        l.name = e.name.empty() ? "Layer " + std::to_string(i + 1) : e.name.substr(0, 64);
        l.visible = e.visible;
        l.opacity = e.opacity;
        layers.push_back(std::move(l));
    }
    return layers;
}

inline std::optional<std::vector<Layer>> open(const std::string& path, const ImageCodec& codec, std::string& error)
{
    error.clear();
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(path, ec);
    if (ec)
    {
        error = "The file cannot be read";
        return std::nullopt;
    }
    if (size > (std::uintmax_t{1} << 30))
    {
        error = "The file is too big";
        return std::nullopt;
    }
    std::ifstream in(path, std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!in || (!bytes.empty() && !in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))))
    {
        error = "The file cannot be read";
        return std::nullopt;
    }
    return decode(bytes, codec, error);
}

} // namespace ora
