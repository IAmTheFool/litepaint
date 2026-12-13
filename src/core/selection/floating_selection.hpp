#pragma once
#include <cstdint>
#include <optional>
#include <utility>
#include "core/document/artwork.hpp"
#include "core/raster/blend.hpp"
#include "core/selection/selection_mask.hpp"
#include "core/selection/transform.hpp"

// Pixels lifted off the picture (or pasted) that can still be moved. It is
// shown by painting it into the picture, remembering what it covers, so what is
// on screen is exactly what commit() keeps. The Artwork edit stays open from
// lift()/paste() to commit(), so the whole session is ONE undo step.
//
// Move:        moveTo
// Ctrl+drag:   stamp() once, then moveTo
// Shift+drag:  stamp() before every moveTo
class FloatingSelection
{
public:
    // False once something else ended the edit (New, Open, another edit).
    bool alive(const Artwork& art) const { return !pixels_.empty() && art.editOpen() && art.session() == session_; }

    int x() const { return x_; }
    int y() const { return y_; }
    IRect frame() const { return IRect{x_, y_, x_ + pixels_.width(), y_ + pixels_.height()}; }

    // The pixels as the clipboard gets them: what the mask leaves out is clear.
    static Bitmap masked(Bitmap pixels, const SelectionMask& mask)
    {
        for (int y = 0; y < pixels.height(); ++y)
            for (int x = 0; x < pixels.width(); ++x)
                if (!mask.contains(mask.box().x0 + x, mask.box().y0 + y))
                    pixels.at(x, y) = Rgba8{0, 0, 0, 0};
        return pixels;
    }
    Bitmap image() const { return masked(pixels_, mask_); }

    // Copies the masked pixels out and fills the hole with `hole` (Color 2).
    bool lift(Artwork& art, SelectionMask mask, Rgba8 hole)
    {
        if (mask.empty())
            return false;
        const IRect box = mask.box();
        start(art, art.bitmap().extract(box), std::move(mask), box.x0, box.y0);
        art.touch(box);
        for (int y = box.y0; y < box.y1; ++y)
            for (int x = box.x0; x < box.x1; ++x)
                if (mask_.contains(x, y))
                    art.pixels().at(x, y) = hole;
        art.changed(box);
        show(art);
        return true;
    }

    // A clipboard or file image as a floating selection; there is no hole.
    bool paste(Artwork& art, Bitmap image, int x, int y)
    {
        if (image.empty())
            return false;
        SelectionMask mask = SelectionMask::rect(image.bounds(), image.bounds());
        start(art, std::move(image), std::move(mask), x, y);
        show(art);
        return true;
    }

    void moveTo(Artwork& art, int x, int y)
    {
        if (!alive(art) || (x == x_ && y == y_))
            return;
        hide(art);
        x_ = x;
        y_ = y;
        show(art);
    }

    // Stretches to `to` (nearest neighbor). Always from the pixels as they were
    // before the first stretch, so shrinking and growing back loses nothing.
    void resize(Artwork& art, const IRect& to)
    {
        if (!alive(art) || to.empty() || to == frame())
            return;
        if (source_.empty())
        {
            source_ = pixels_;
            sourceMask_ = mask_;
        }
        hide(art);
        const int w = to.width(), h = to.height(), sw = source_.width(), sh = source_.height();
        Bitmap out(w, h, Rgba8{0, 0, 0, 0});
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                out.at(x, y) = source_.at(x * sw / w, y * sh / h);
        const int ox = originX_, oy = originY_;
        mask_ = SelectionMask::where(IRect{ox, oy, ox + w, oy + h}, [&](int x, int y) {
            return sourceMask_.contains(ox + (x - ox) * sw / w, oy + (y - oy) * sh / h);
        });
        pixels_ = std::move(out);
        x_ = to.x0;
        y_ = to.y0;
        show(art);
    }

    // The selected pixels, where the floating selection is now.
    SelectionMask shape() const
    {
        return SelectionMask::where(frame(), [&](int x, int y) {
            return mask_.contains(originX_ + x - x_, originY_ + y - y_);
        });
    }

    // Rotates, flips or inverts the floating pixels about their center.
    void transform(Artwork& art, Transform t)
    {
        if (!alive(art))
            return;
        hide(art);
        const int w = pixels_.width(), h = pixels_.height();
        Bitmap out = transformed(pixels_, t);
        const int ox = originX_, oy = originY_;
        mask_ = SelectionMask::where(IRect{ox, oy, ox + out.width(), oy + out.height()}, [&](int x, int y) {
            const Source s = sourceOf(t, x - ox, y - oy, w, h);
            return mask_.contains(ox + s.x, oy + s.y);
        });
        x_ += (w - out.width()) / 2;
        y_ += (h - out.height()) / 2;
        pixels_ = std::move(out);
        source_ = Bitmap(); // the next stretch starts from the turned pixels
        show(art);
    }

    // Leaves a copy where the selection is now.
    void stamp(Artwork& art)
    {
        if (alive(art))
            under_ = art.bitmap().extract(frame());
    }

    // Transparent selection: pixels of this color are not dropped.
    void setTransparent(Artwork& art, std::optional<Rgba8> key)
    {
        key_ = key;
        if (!alive(art))
            return;
        hide(art);
        show(art);
    }

    void commit(Artwork& art)
    {
        if (alive(art))
            art.commitEdit();
        clear();
    }

    // Esc: the picture goes back to how it was before lift() or paste().
    void cancel(Artwork& art)
    {
        if (alive(art))
            art.abortEdit();
        clear();
    }

    // Delete: the selection goes away, the hole stays.
    void erase(Artwork& art)
    {
        if (alive(art))
            hide(art);
        commit(art);
    }

private:
    void start(Artwork& art, Bitmap pixels, SelectionMask mask, int x, int y)
    {
        art.beginEdit();
        session_ = art.session();
        pixels_ = std::move(pixels);
        source_ = Bitmap();
        mask_ = std::move(mask);
        originX_ = mask_.box().x0;
        originY_ = mask_.box().y0;
        x_ = x;
        y_ = y;
    }

    void show(Artwork& art)
    {
        const IRect c = art.bitmap().bounds().intersect(frame());
        under_ = art.bitmap().extract(c);
        if (c.empty())
            return;
        art.touch(c);
        for (int y = c.y0; y < c.y1; ++y)
            for (int x = c.x0; x < c.x1; ++x)
            {
                const int sx = x - x_, sy = y - y_;
                if (!mask_.contains(originX_ + sx, originY_ + sy))
                    continue;
                const Rgba8 p = pixels_.at(sx, sy);
                if (key_ && p == *key_)
                    continue;
                Rgba8& d = art.pixels().at(x, y);
                d = raster::over(d, p);
            }
        art.changed(c);
    }

    void hide(Artwork& art)
    {
        const IRect c = art.bitmap().bounds().intersect(frame());
        if (c.empty())
            return;
        art.pixels().blit(under_, c.x0, c.y0);
        art.changed(c);
    }

    void clear()
    {
        pixels_ = Bitmap();
        under_ = Bitmap();
        source_ = Bitmap();
        sourceMask_ = SelectionMask();
        mask_ = SelectionMask();
    }

    Bitmap pixels_, under_, source_;
    SelectionMask mask_, sourceMask_;
    std::optional<Rgba8> key_;
    int x_ = 0, y_ = 0, originX_ = 0, originY_ = 0;
    std::uint64_t session_ = 0;
};
