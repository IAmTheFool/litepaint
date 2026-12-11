#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/history.hpp"
#include "core/geometry/irect.hpp"
#include "core/raster/bitmap.hpp"

// The size, in pixels, of the squares the history saves pixels in (Decision D2).
// A stroke costs memory only for the squares it crossed.
inline constexpr int kChunkSize = 128;

// The pixels of one square at one moment. A square that is all one color (the blank
// page under a new stroke, the page after Clear) is kept as that color alone, which
// costs no memory; anything else keeps its pixels.
class PixelBlock
{
public:
    PixelBlock() = default;
    explicit PixelBlock(Bitmap&& pixels) : w_(pixels.width()), h_(pixels.height())
    {
        solid_ = pixels.uniform();
        if (!solid_)
            pixels_ = std::move(pixels);
    }

    int width() const { return w_; }
    int height() const { return h_; }
    bool isSolid() const { return solid_.has_value(); }
    // Memory held: nothing for a solid block.
    std::size_t bytes() const { return pixels_.byteSize(); }

    // Puts the block's pixels on `dst` with its top-left corner at (x, y).
    void writeTo(Bitmap& dst, int x, int y) const
    {
        if (solid_)
            dst.fillRect(IRect{x, y, x + w_, y + h_}, *solid_);
        else
            dst.blit(pixels_, x, y);
    }

    // The pixels as a bitmap (for tests and tools that want them).
    Bitmap toBitmap() const
    {
        if (!solid_)
            return pixels_;
        return Bitmap(w_, h_, *solid_);
    }

private:
    int w_ = 0, h_ = 0;
    std::optional<Rgba8> solid_;
    Bitmap pixels_;
};

// One square of an edit: where it is and the pixels in it before and after.
struct ChunkDelta
{
    IRect rect;
    PixelBlock before, after;
};

// An edit of the pixels, as the squares that changed. apply() puts the "after"
// pixels back, revert() the "before" ones; each is a plain copy (or a fill, for a
// solid block), so both are exact and cost only what was changed.
class PixelDeltaCommand final : public Command
{
public:
    explicit PixelDeltaCommand(std::vector<ChunkDelta> deltas) : deltas_(std::move(deltas))
    {
        for (const ChunkDelta& d : deltas_)
        {
            bytes_ += d.before.bytes() + d.after.bytes();
            box_ = box_.united(d.rect);
        }
    }

    IRect apply(Page& page) override
    {
        for (const ChunkDelta& d : deltas_)
            d.after.writeTo(page.bitmap, d.rect.x0, d.rect.y0);
        return box_;
    }
    IRect revert(Page& page) override
    {
        for (const ChunkDelta& d : deltas_)
            d.before.writeTo(page.bitmap, d.rect.x0, d.rect.y0);
        return box_;
    }
    std::size_t bytes() const override { return bytes_; }

    const std::vector<ChunkDelta>& deltas() const { return deltas_; }

private:
    std::vector<ChunkDelta> deltas_;
    std::size_t bytes_ = 0;
    IRect box_;
};
