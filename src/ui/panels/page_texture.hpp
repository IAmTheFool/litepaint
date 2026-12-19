#pragma once
#include <algorithm>
#include <memory>
#include <vector>
#include "liteui.hpp"
#include "core/document/artwork.hpp"
#include "core/document/changed_region.hpp"
#include "core/geometry/irect.hpp"

// The picture as the GPU sees it: the artwork's pixels in CanvasTextures that the
// canvas draws with one textured rectangle each (replacing the stroke
// replay). The Artwork stays the source of truth; this only copies from it.
//
// The picture is cut into TILES of at most kTile x kTile pixels, one texture each,
// for two reasons that are liteui's: a texture bigger than the graphics card's limit
// is silently not drawn at all, and shrinking a texture (zoom below 100%) rebuilds
// its whole mip chain every time a pixel changes, so a stroke must only cost the
// tile it is in. A default page is one tile.
//
// sync() copies what changed (only the changed box, from Artwork::takeChanged());
// draw() puts the tiles on the canvas. Both are UI-thread only.
class PageTexture
{
public:
    static constexpr int kTile = 2048;

    int width() const { return w_; }
    int height() const { return h_; }
    std::size_t tileCount() const { return tiles_.size(); }

    // Whether the picture MAY have a pixel that is not opaque (the checkerboard goes under it only
    // then). Exact after a full copy; after a partial one it can only turn true, so a picture
    // whose last transparent pixel was painted over keeps its checkerboard until the next full copy.
    bool hasTransparency() const { return transparent_; }

    // Makes the textures match the artwork: new textures (and a full copy) when its
    // size is not the one they have, a full copy when everything changed or nothing
    // was copied yet, else only the box that changed. Nothing to do when nothing did.
    void sync(const Artwork& art, const ChangedRegion& changed)
    {
        const IRect all = art.bitmap().bounds();
        bool full = changed.all();
        if (all.width() != w_ || all.height() != h_)
        {
            rebuild(all.width(), all.height());
            full = true;
        }
        if (!full && !changed.any())
            return;
        const IRect box = full ? all : all.intersect(changed.bounds());
        if (full)
            transparent_ = false;
        copy(art, box);
    }

    // Draws the tiles that reach `visible` (pixels), at their place under the
    // canvas's current transform, which must map one document unit to one pixel of
    // the picture. Hard pixels when zoomed in, filtered when zoomed out.
    void draw(CanvasContext& ctx, const IRect& visible) const
    {
        ctx.setImageSampling(ImageSampling::Auto);
        for (int ty = 0; ty < rows_; ++ty)
            for (int tx = 0; tx < cols_; ++tx)
            {
                if (tileRect(tx, ty).intersect(visible).empty())
                    continue;
                ctx.drawTexture(tiles_[index(tx, ty)], static_cast<float>(tx * kTile), static_cast<float>(ty * kTile));
            }
    }

private:
    std::size_t index(int tx, int ty) const { return static_cast<std::size_t>(ty) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(tx); }

    IRect tileRect(int tx, int ty) const
    {
        return IRect{tx * kTile, ty * kTile, std::min((tx + 1) * kTile, w_), std::min((ty + 1) * kTile, h_)};
    }

    void rebuild(int w, int h)
    {
        w_ = w;
        h_ = h;
        cols_ = (w + kTile - 1) / kTile;
        rows_ = (h + kTile - 1) / kTile;
        tiles_.clear();
        for (int ty = 0; ty < rows_; ++ty)
            for (int tx = 0; tx < cols_; ++tx)
            {
                const IRect r = tileRect(tx, ty);
                // Straight: the Bitmap is straight alpha, and liteui premultiplies on upload (only
                // the changed box). Opaque pixels come out the same.
                tiles_.push_back(std::make_shared<CanvasTexture>(r.width(), r.height(), PixelFormat::RGBA8_UNORM,
                                                                 TextureAlpha::Straight));
            }
    }

    // One layer, shown and fully opaque: the picture IS that layer's bitmap, so it is copied as it is.
    // Otherwise each part is put together from the layers first, a tile at a time, so
    // the temporary never exceeds one tile.
    static bool isPlain(const Artwork& art)
    {
        return art.layerCount() == 1 && art.layers().front().visible && art.layers().front().opacity == 255;
    }

    // Copies the picture inside `box` into the tiles it reaches.
    void copy(const Artwork& art, const IRect& box)
    {
        const bool plain = isPlain(art);
        for (int ty = box.y0 / kTile; !box.empty() && ty <= (box.y1 - 1) / kTile; ++ty)
            for (int tx = box.x0 / kTile; tx <= (box.x1 - 1) / kTile; ++tx)
            {
                const IRect tile = tileRect(tx, ty);
                const IRect part = tile.intersect(box);
                if (part.empty())
                    continue;
                if (plain)
                {
                    const Bitmap& bm = art.bitmap();
                    transparent_ = transparent_ || bm.hasTransparency(part);
                    tiles_[index(tx, ty)]->update(part.x0 - tile.x0, part.y0 - tile.y0, part.width(), part.height(),
                                                  &bm.at(part.x0, part.y0), static_cast<std::size_t>(bm.width()) * sizeof(Rgba8));
                    continue;
                }
                const Bitmap flat = art.flatRegion(part);
                transparent_ = transparent_ || flat.hasTransparency();
                tiles_[index(tx, ty)]->update(part.x0 - tile.x0, part.y0 - tile.y0, part.width(), part.height(), flat.data(),
                                              static_cast<std::size_t>(flat.width()) * sizeof(Rgba8));
            }
    }

    int w_ = 0, h_ = 0, cols_ = 0, rows_ = 0;
    bool transparent_ = false;
    std::vector<std::shared_ptr<CanvasTexture>> tiles_;
};
