#pragma once
#include <cstddef>
#include <cstdint>
#include "core/document/artwork.hpp"
#include "core/geometry/irect.hpp"
#include "core/raster/blend.hpp"
#include "core/text/text_engine.hpp"

// The open text box's pixels, held on the picture inside one edit of the Artwork
// so that they can be taken off again (abortEdit) and redrawn. What is on screen
// is exactly what keep() keeps, as one undo step.
class TextPreview
{
public:
    // Draws afresh. `back` is used only when `opaque`.
    void draw(Artwork& art, const IRect& box, const TextPixels& text, float fontSize, bool opaque, Rgba8 back)
    {
        takeOff(art);
        art.beginEdit();
        edit_ = art.session();
        if (opaque)
            fill(art, box.intersect(art.bitmap().bounds()), back);
        blend(art, box, text, static_cast<int>(fontSize / 4));
    }

    void takeOff(Artwork& art)
    {
        if (owns(art))
            art.abortEdit();
        edit_ = 0;
    }

    void keep(Artwork& art)
    {
        if (owns(art))
            art.commitEdit();
        edit_ = 0;
    }

    void forget() { edit_ = 0; }

private:
    // Another edit, or a new picture, changes the session: then nothing is ours.
    bool owns(const Artwork& art) const { return edit_ != 0 && art.accepting() && art.session() == edit_; }

    static void fill(Artwork& art, const IRect& r, Rgba8 color)
    {
        art.touch(r); // save the pixels for undo before writing
        for (int y = r.y0; y < r.y1; ++y)
            for (int x = r.x0; x < r.x1; ++x)
                art.pixels().at(x, y) = color;
        art.changed(r);
    }

    // `lean`: italics may reach this far past the box's sides; more is cut off.
    static void blend(Artwork& art, const IRect& box, const TextPixels& t, int lean)
    {
        if (!t.image.valid())
            return;
        const int ox = box.x0 + t.x, oy = box.y0 + t.y;
        const IRect r = IRect{ox, oy, ox + t.image.width, oy + t.image.height}
                            .intersect(IRect{box.x0 - lean, box.y0, box.x1 + lean, box.y1})
                            .intersect(art.bitmap().bounds());
        if (r.empty())
            return;
        art.touch(r);
        for (int y = r.y0; y < r.y1; ++y)
            for (int x = r.x0; x < r.x1; ++x)
            {
                const std::size_t i = (static_cast<std::size_t>(y - oy) * static_cast<std::size_t>(t.image.width) +
                                       static_cast<std::size_t>(x - ox)) *
                                      4;
                const Rgba8 src{t.image.rgba[i], t.image.rgba[i + 1], t.image.rgba[i + 2], t.image.rgba[i + 3]};
                art.pixels().at(x, y) = raster::over(art.pixels().at(x, y), src);
            }
        art.changed(r);
    }

    std::uint64_t edit_ = 0; // the session of the open edit, 0 = none
};
