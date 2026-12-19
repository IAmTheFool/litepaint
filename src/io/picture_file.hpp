#pragma once
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "core/document/artwork_snapshot.hpp"
#include "core/image/image_codec.hpp"
#include "core/image/save_settings.hpp"
#include "io/image_file.hpp"
#include "io/ora_file.hpp"

// Opening and saving a picture of layers: the one place that knows which names keep layers.
// An .ora file (io/ora_file.hpp) does; every other format is one flat picture (io/image_file.hpp), opened
// as one layer and written from the picture as seen. Pure, so it runs on a worker thread.
namespace picturefile
{

// The layers of the file at `path`, bottom first (one layer for a flat picture), or nothing with the reason.
inline std::optional<std::vector<Layer>> open(const std::string& path, const ImageCodec& codec, std::string& error)
{
    if (imagefile::isOra(path))
        return ora::open(path, codec, error);
    std::optional<Bitmap> flat = imagefile::open(path, codec, error);
    if (!flat)
        return std::nullopt;
    std::vector<Layer> one;
    one.push_back(Layer{std::move(*flat), "Background"});
    return one;
}

// Whether saving `layerCount` layers to `path` loses them: only .ora keeps them.
inline bool flattens(const std::string& path, std::size_t layerCount) { return layerCount > 1 && !imagefile::isOra(path); }

// Writes the snapshot (taken with snapshot(imagefile::isOra(path)) so that an .ora has its layers).
inline bool save(const ArtworkSnapshot& snap, const std::string& path, const ImageCodec& codec, const SaveSettings& settings,
                 std::string& error)
{
    return imagefile::isOra(path) ? ora::save(snap, path, codec, error) : imagefile::save(snap.bitmap, path, codec, settings, error);
}

} // namespace picturefile
