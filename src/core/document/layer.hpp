#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include "core/raster/bitmap.hpp"

// The most layers a picture may have. Every layer is a full bitmap (up to 8192 x 8192 x 4
// bytes), so the count is limited, and a failed allocation for a layer is reported, not fatal.
inline constexpr std::size_t kMaxLayers = 32;

// What about a layer is not its pixels: its name, whether it is shown and how opaque it is
// (0 to 255, applied on top of the pixels' own alpha when layers are put together).
struct LayerProps
{
    std::string name;
    bool visible = true;
    std::uint8_t opacity = 255;

    friend bool operator==(const LayerProps&, const LayerProps&) = default;
};

// One layer of the picture: straight-alpha RGBA8 pixels and how they are shown.
// All layers of a picture have the same size.
struct Layer
{
    Bitmap bitmap;
    std::string name;
    bool visible = true;
    std::uint8_t opacity = 255;

    LayerProps props() const { return LayerProps{name, visible, opacity}; }
    void setProps(const LayerProps& p)
    {
        name = p.name;
        visible = p.visible;
        opacity = p.opacity;
    }
};
