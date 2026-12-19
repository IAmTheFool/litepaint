#pragma once
#include <string>
#include "core/document/layer_ops.hpp"
#include "state/app_state.hpp"

// The layers panel's commands: free functions of the state, like the Image menu's
// (state/image_commands.hpp). Every one first finishes what a tool still holds (a shape being edited, a
// selection lifted from the active layer), so the pixels it works on are on the page and the undo step
// goes where the user expects. The operations themselves are in core/document/layer_ops.hpp.
namespace layercmd
{

inline bool canDelete(const AppState& s) { return s.artwork.layerCount() > 1; }
inline bool canMergeDown(const AppState& s) { return s.artwork.activeLayer() > 0; }
inline bool canFlatten(const AppState& s) { return s.artwork.layerCount() > 1; }
inline bool canAdd(const AppState& s) { return s.artwork.layerCount() < kMaxLayers; }

// Why Add and Duplicate say no.
inline void tellLimit(AppState& s)
{
    s.notice.set(s.artwork.layerCount() >= kMaxLayers ? "A picture can have at most " + std::to_string(kMaxLayers) + " layers"
                                                       : "Not enough memory for another layer");
}

inline void add(AppState& s)
{
    s.finishToolWork();
    if (!layerops::addLayer(s.artwork))
        tellLimit(s);
}

inline void duplicate(AppState& s)
{
    s.finishToolWork();
    if (!layerops::duplicateLayer(s.artwork))
        tellLimit(s);
}

inline void removeActive(AppState& s)
{
    s.finishToolWork();
    layerops::deleteLayer(s.artwork, s.artwork.activeLayer());
}

// Up is toward the top of the stack, the way the panel lists them.
inline void moveActiveUp(AppState& s)
{
    s.finishToolWork();
    layerops::moveLayer(s.artwork, s.artwork.activeLayer(), s.artwork.activeLayer() + 1);
}

inline void moveActiveDown(AppState& s)
{
    s.finishToolWork();
    if (s.artwork.activeLayer() > 0)
        layerops::moveLayer(s.artwork, s.artwork.activeLayer(), s.artwork.activeLayer() - 1);
}

inline void mergeActiveDown(AppState& s)
{
    s.finishToolWork();
    layerops::mergeLayerDown(s.artwork, s.artwork.activeLayer());
}

inline void flattenAll(AppState& s)
{
    s.finishToolWork();
    layerops::flattenLayers(s.artwork);
}

// Picks the layer the tools paint on.
inline void select(AppState& s, std::size_t index)
{
    s.finishToolWork();
    s.artwork.setActiveLayer(index);
}

inline void toggleVisible(AppState& s, std::size_t index)
{
    s.finishToolWork();
    if (index < s.artwork.layerCount())
        layerops::setLayerVisible(s.artwork, index, !s.artwork.layers()[index].visible);
}

// `percent` is 0 to 100, as the panel's slider shows it.
inline void setOpacityPercent(AppState& s, std::size_t index, int percent)
{
    s.finishToolWork();
    const int p = std::clamp(percent, 0, 100);
    layerops::setLayerOpacity(s.artwork, index, static_cast<std::uint8_t>((p * 255 + 50) / 100));
}

inline int opacityPercent(const Layer& l) { return (l.opacity * 100 + 127) / 255; }

inline void rename(AppState& s, std::size_t index, std::string name)
{
    s.finishToolWork();
    layerops::renameLayer(s.artwork, index, std::move(name));
}

} // namespace layercmd
