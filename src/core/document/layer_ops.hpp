#pragma once
#include <algorithm>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include "core/document/artwork.hpp"
#include "core/document/layer_commands.hpp"

// The layer operations: each is ONE undo step, returns whether it did anything (a
// refused or pointless request records nothing and leaves every revision alone), and commits an edit in
// progress first. Indexes count from the bottom layer, 0.
//
// A new layer is as big as the picture, so adding one can run out of memory: that is caught and
// reported as `false`, never thrown. The selection and the tools hold pixels of the ACTIVE layer, so
// the state layer (state/layer_commands.hpp) finishes them before it calls these.
namespace layerops
{

inline constexpr std::size_t kMaxNameLength = 64;

// "Layer 2", "Layer 3"...: the lowest number that no layer is named yet.
inline std::string freshName(const Artwork& art, const std::string& stem = "Layer")
{
    for (std::size_t n = art.layerCount() + 1;; ++n)
    {
        const std::string name = stem + " " + std::to_string(n);
        const auto& ls = art.layers();
        if (std::none_of(ls.begin(), ls.end(), [&](const Layer& l) { return l.name == name; }))
            return name;
    }
}

// A transparent layer above the active one, which becomes the active layer.
inline bool addLayer(Artwork& art)
{
    art.commitEdit();
    if (art.layerCount() >= kMaxLayers)
        return false;
    try
    {
        Layer l{Bitmap(art.width(), art.height(), Rgba8{0, 0, 0, 0}), freshName(art)};
        art.run(std::make_unique<AddLayerCommand>(art.activeLayer() + 1, std::move(l)));
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    return true;
}

// A copy of the active layer (pixels and all) right above it, which becomes the active layer.
inline bool duplicateLayer(Artwork& art)
{
    art.commitEdit();
    if (art.layerCount() >= kMaxLayers)
        return false;
    try
    {
        Layer l = art.layers()[art.activeLayer()];
        l.name += " copy";
        art.run(std::make_unique<AddLayerCommand>(art.activeLayer() + 1, std::move(l)));
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    return true;
}

// Removes a layer. A picture keeps at least one layer.
inline bool deleteLayer(Artwork& art, std::size_t index)
{
    art.commitEdit();
    if (art.layerCount() < 2 || index >= art.layerCount())
        return false;
    art.run(std::make_unique<DeleteLayerCommand>(index));
    return true;
}

// Moves a layer to place `to` (clamped to the stack); it becomes the active layer.
inline bool moveLayer(Artwork& art, std::size_t from, std::size_t to)
{
    art.commitEdit();
    if (from >= art.layerCount())
        return false;
    to = std::min(to, art.layerCount() - 1);
    if (to == from)
        return false;
    art.run(std::make_unique<MoveLayerCommand>(from, to));
    return true;
}

// Changes what is not pixels: name (cut to kMaxNameLength, never empty), visibility, opacity.
inline bool setLayerProps(Artwork& art, std::size_t index, LayerProps next)
{
    art.commitEdit();
    if (index >= art.layerCount())
        return false;
    if (next.name.size() > kMaxNameLength)
        next.name.resize(kMaxNameLength);
    const LayerProps before = art.layers()[index].props();
    if (next.name.empty())
        next.name = before.name;
    if (next == before)
        return false;
    art.run(std::make_unique<LayerPropsCommand>(index, before, std::move(next)));
    return true;
}

inline bool setLayerVisible(Artwork& art, std::size_t index, bool visible)
{
    if (index >= art.layerCount())
        return false;
    LayerProps p = art.layers()[index].props();
    p.visible = visible;
    return setLayerProps(art, index, std::move(p));
}

inline bool setLayerOpacity(Artwork& art, std::size_t index, std::uint8_t opacity)
{
    if (index >= art.layerCount())
        return false;
    LayerProps p = art.layers()[index].props();
    p.opacity = opacity;
    return setLayerProps(art, index, std::move(p));
}

inline bool renameLayer(Artwork& art, std::size_t index, std::string name)
{
    if (index >= art.layerCount())
        return false;
    LayerProps p = art.layers()[index].props();
    p.name = std::move(name);
    return setLayerProps(art, index, std::move(p));
}

// Paints a layer onto the one below it and removes it. Not for the bottom layer.
inline bool mergeLayerDown(Artwork& art, std::size_t index)
{
    art.commitEdit();
    if (index == 0 || index >= art.layerCount())
        return false;
    try
    {
        Bitmap merged = layers::mergedDown(art.layers()[index - 1], art.layers()[index]);
        art.run(std::make_unique<MergeDownCommand>(index, std::move(merged)));
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    return true;
}

// Makes the picture one layer: the visible layers put together. Hidden layers are dropped.
inline bool flattenLayers(Artwork& art)
{
    art.commitEdit();
    if (art.layerCount() < 2)
        return false;
    try
    {
        art.run(std::make_unique<FlattenCommand>(art.flat()));
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    return true;
}

} // namespace layerops
