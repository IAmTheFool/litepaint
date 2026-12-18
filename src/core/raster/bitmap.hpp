#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/geometry/irect.hpp"
#include "core/image/raster_image.hpp"

static_assert(sizeof(Rgba8) == 4 && std::is_trivially_copyable_v<Rgba8>,
              "Bitmap copies pixels as raw bytes: Rgba8 must be 4 plain bytes, r g b a");

// The picture itself: width x height pixels of Rgba8, row after row from the top,
// no padding. Straight (not premultiplied) alpha, like everything
// else in core/. A Bitmap is a plain value: copying it copies the pixels, moving
// it moves the buffer.
//
// Positions are whole pixels with (0, 0) the top-left one. at() and row() trust
// the caller (checked with contains() or by clipping to bounds()); get() and the
// rectangle operations never look outside the bitmap: they clip.
class Bitmap
{
public:
    Bitmap() = default;

    // A width x height bitmap with every pixel `fill`. A size that is not positive
    // gives the empty 0 x 0 bitmap. May throw std::bad_alloc for a huge size.
    Bitmap(int width, int height, Rgba8 fill)
    {
        if (width <= 0 || height <= 0)
            return;
        w_ = width;
        h_ = height;
        px_.assign(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_), fill);
    }

    int width() const { return w_; }
    int height() const { return h_; }
    bool empty() const { return w_ == 0; }
    IRect bounds() const { return IRect{0, 0, w_, h_}; }
    bool contains(int x, int y) const { return x >= 0 && x < w_ && y >= 0 && y < h_; }

    // Bytes the pixels take (4 per pixel): what the history budget counts.
    std::size_t byteSize() const { return px_.size() * sizeof(Rgba8); }

    Rgba8& at(int x, int y) { return px_[index(x, y)]; }
    const Rgba8& at(int x, int y) const { return px_[index(x, y)]; }
    // The pixel, or transparent black outside the bitmap.
    Rgba8 get(int x, int y) const { return contains(x, y) ? at(x, y) : Rgba8{0, 0, 0, 0}; }

    Rgba8* row(int y) { return px_.data() + index(0, y); }
    const Rgba8* row(int y) const { return px_.data() + index(0, y); }
    Rgba8* data() { return px_.data(); }
    const Rgba8* data() const { return px_.data(); }

    void fill(Rgba8 c) { std::fill(px_.begin(), px_.end(), c); }

    // Sets the pixels of `r` (clipped to the bitmap) to `c`.
    void fillRect(const IRect& r, Rgba8 c)
    {
        const IRect clip = bounds().intersect(r);
        for (int y = clip.y0; y < clip.y1; ++y)
            std::fill(row(y) + clip.x0, row(y) + clip.x1, c);
    }

    // The one color every pixel of `r` (clipped to the bitmap) has, or nothing when they differ
    // (or `r` has no pixels in the bitmap).
    std::optional<Rgba8> uniform(const IRect& r) const
    {
        const IRect clip = bounds().intersect(r);
        if (clip.empty())
            return std::nullopt;
        const Rgba8 first = at(clip.x0, clip.y0);
        std::uint32_t word;
        std::memcpy(&word, &first, sizeof word);
        // Compared four bytes at a time: this runs over every square an edit touched.
        for (int y = clip.y0; y < clip.y1; ++y)
        {
            const Rgba8* p = row(y) + clip.x0;
            std::uint32_t acc = 0;
            for (int x = 0; x < clip.width(); ++x)
            {
                std::uint32_t w;
                std::memcpy(&w, p + x, sizeof w);
                acc |= w ^ word;
            }
            if (acc != 0)
                return std::nullopt;
        }
        return first;
    }
    std::optional<Rgba8> uniform() const { return uniform(bounds()); }

    // True when some pixel of `r` (clipped to the bitmap) is not fully opaque. Reads only the
    // alpha bytes, so it is cheap enough to run over every box that changes.
    bool hasTransparency(const IRect& r) const
    {
        const IRect clip = bounds().intersect(r);
        for (int y = clip.y0; y < clip.y1; ++y)
        {
            const Rgba8* p = row(y) + clip.x0;
            std::uint8_t lowest = 255;
            for (int x = 0; x < clip.width(); ++x)
                lowest = std::min(lowest, p[x].a);
            if (lowest != 255)
                return true;
        }
        return false;
    }
    bool hasTransparency() const { return hasTransparency(bounds()); }

    // A copy of the pixels of `r`, clipped to the bitmap first: the result is as
    // big as the part of `r` that was inside (0 x 0 when none was). Use
    // bounds().intersect(r) to know where the copy came from.
    Bitmap extract(const IRect& r) const
    {
        const IRect clip = bounds().intersect(r);
        Bitmap out;
        if (clip.empty())
            return out;
        out.w_ = clip.width();
        out.h_ = clip.height();
        out.px_.resize(static_cast<std::size_t>(out.w_) * static_cast<std::size_t>(out.h_));
        for (int y = 0; y < out.h_; ++y)
            std::memcpy(out.row(y), row(clip.y0 + y) + clip.x0, static_cast<std::size_t>(out.w_) * sizeof(Rgba8));
        return out;
    }

    // Writes `src` into this bitmap with its top-left corner at (dx, dy), replacing
    // the pixels under it (no blending). The part that falls outside is dropped.
    void blit(const Bitmap& src, int dx, int dy)
    {
        const IRect clip = bounds().intersect(IRect{dx, dy, dx + src.w_, dy + src.h_});
        for (int y = clip.y0; y < clip.y1; ++y)
            std::memcpy(row(y) + clip.x0, src.row(y - dy) + (clip.x0 - dx),
                        static_cast<std::size_t>(clip.width()) * sizeof(Rgba8));
    }

    // Copies the pixels of `src` (clipped to the bitmap) so that its top-left
    // corner lands on (dx, dy), inside this same bitmap. The two places may
    // overlap: the result is as if the source had been copied out first. What
    // falls outside is dropped.
    void copyRect(const IRect& src, int dx, int dy)
    {
        const IRect from = bounds().intersect(src);
        if (from.empty())
            return;
        // Shift the clipped source by the same amount the original would move, then
        // clip the destination too, and cut the source down to match.
        const int ox = dx + (from.x0 - src.x0), oy = dy + (from.y0 - src.y0);
        const IRect to = bounds().intersect(IRect{ox, oy, ox + from.width(), oy + from.height()});
        if (to.empty())
            return;
        const int sx = from.x0 + (to.x0 - ox), sy = from.y0 + (to.y0 - oy);
        const std::size_t bytes = static_cast<std::size_t>(to.width()) * sizeof(Rgba8);
        // Rows are visited so that a source row is never overwritten before it is read.
        if (to.y0 <= sy)
            for (int y = 0; y < to.height(); ++y)
                std::memmove(row(to.y0 + y) + to.x0, row(sy + y) + sx, bytes);
        else
            for (int y = to.height() - 1; y >= 0; --y)
                std::memmove(row(to.y0 + y) + to.x0, row(sy + y) + sx, bytes);
    }

    // ---- the picture as the ports see it (RGBA bytes) ----

    // A bitmap holding `image`, or the empty bitmap when the image is not valid().
    static Bitmap fromImage(const RasterImage& image)
    {
        Bitmap b;
        if (!image.valid())
            return b;
        b.w_ = image.width;
        b.h_ = image.height;
        b.px_.resize(static_cast<std::size_t>(b.w_) * static_cast<std::size_t>(b.h_));
        std::memcpy(b.px_.data(), image.rgba.data(), image.rgba.size());
        return b;
    }

    RasterImage toImage() const
    {
        RasterImage out;
        out.width = w_;
        out.height = h_;
        out.rgba.resize(px_.size() * sizeof(Rgba8));
        if (!px_.empty())
            std::memcpy(out.rgba.data(), px_.data(), out.rgba.size());
        return out;
    }

    friend bool operator==(const Bitmap& a, const Bitmap& b)
    {
        return a.w_ == b.w_ && a.h_ == b.h_ &&
               (a.px_.empty() || std::memcmp(a.px_.data(), b.px_.data(), a.px_.size() * sizeof(Rgba8)) == 0);
    }

private:
    std::size_t index(int x, int y) const
    {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(x);
    }

    int w_ = 0, h_ = 0;
    std::vector<Rgba8> px_;
};
