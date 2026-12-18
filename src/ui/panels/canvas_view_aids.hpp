#pragma once
#include <algorithm>
#include <cmath>
#include "liteui.hpp"
#include "core/document/artwork.hpp"
#include "core/geometry/irect.hpp"
#include "core/viewport/grid.hpp"
#include "core/viewport/viewport.hpp"
#include "ui/panels/checkerboard.hpp"
#include "ui/color_convert.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/panels/page_texture.hpp"

// What the View tab's Gridlines and Thumbnail add to the canvas. The arithmetic is in
// core/viewport/ (grid.hpp, navigator.hpp, unit-tested); this is only the drawing, and
// the box the thumbnail takes up, so the damage tracker can repaint it when the picture
// changes (canvas_damage.hpp).

// The thumbnail panel on the canvas, with a unit to spare; empty when it is not shown.
inline DirtyRect navigatorDamage(const Viewport& vp)
{
    const NavigatorLayout n = vp.navigator();
    return n.shown ? DirtyRect{n.x - 1.0f, n.y - 1.0f, n.w + 2.0f, n.h + 2.0f} : DirtyRect{};
}

inline bool intersects(const DirtyRect& a, const DirtyRect& b)
{
    return !a.empty() && !b.empty() && a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

// One line per pixel boundary over the part of the page that `area` (the canvas region
// being repainted) shows. Lines are one DEVICE pixel wide and sit on a device pixel, so
// they are crisp at any display scale; the caller checks gridVisible() first.
inline void drawGrid(CanvasContext& ctx, const PageGeometry& pg, float dpr, const DirtyRect& area, int docW, int docH)
{
    const float x0 = std::max({area.x, pg.ox, 0.0f});
    const float x1 = std::min({area.right(), pg.ox + pg.pw, pg.view.availW});
    const float y0 = std::max({area.y, pg.oy, 0.0f});
    const float y1 = std::min({area.bottom(), pg.oy + pg.ph, pg.view.availH});
    if (!(x1 > x0) || !(y1 > y0) || !(dpr > 0.0f))
        return;
    const GridSpan cols = gridSpan(pg.ox, pg.k, x0, x1, docW);
    const GridSpan rows = gridSpan(pg.oy, pg.k, y0, y1, docH);
    if (cols.empty() && rows.empty())
        return;
    auto snap = [dpr](float v) { return (std::floor(v * dpr) + 0.5f) / dpr; }; // the middle of a device pixel
    ctx.setStrokeColor(Color{128, 128, 128, 120});
    ctx.setLineWidth(1.0f / dpr);
    ctx.beginPath();
    for (int c = cols.first; c <= cols.last; ++c)
    {
        const float x = snap(pg.ox + static_cast<float>(c) * pg.k);
        ctx.moveTo(x, y0);
        ctx.lineTo(x, y1);
    }
    for (int r = rows.first; r <= rows.last; ++r)
    {
        const float y = snap(pg.oy + static_cast<float>(r) * pg.k);
        ctx.moveTo(x0, y);
        ctx.lineTo(x1, y);
    }
    ctx.stroke();
}

// The thumbnail: a panel in the bottom right corner with the whole picture shrunk into it,
// from the same textures the canvas draws, and a frame around the part the canvas shows.
inline void drawNavigator(CanvasContext& ctx, const Viewport& vp, const Artwork& artwork, const PageTexture& texture,
                          const DirtyRect& area)
{
    const NavigatorLayout n = vp.navigator();
    if (!n.shown || !intersects(navigatorDamage(vp), area))
        return;
    ctx.setFillColor(Color{45, 45, 48, 240});
    ctx.fillRect(n.x, n.y, n.w, n.h);
    ctx.setStrokeColor(Color{110, 110, 115});
    ctx.setLineWidth(1);
    ctx.strokeRect(n.x + 0.5f, n.y + 0.5f, n.w - 1.0f, n.h - 1.0f);

    ctx.setFillColor(toColor(kPageColor)); // what shows if a texture could not be made
    ctx.fillRect(n.px, n.py, n.pw, n.ph);
    ctx.save(); // the picture, clipped to its box
    ctx.beginPath();
    ctx.rect(n.px, n.py, n.pw, n.ph);
    ctx.clip();
    if (texture.hasTransparency())
        drawCheckerboard(ctx, n.px, n.py, n.pw, n.ph, kNavigatorCheckerCell, DirtyRect{n.px, n.py, n.pw, n.ph});
    ctx.translate(n.px, n.py);
    ctx.scale(n.scale, n.scale);
    texture.draw(ctx, IRect{0, 0, artwork.width(), artwork.height()});
    ctx.restore();

    const DocBox v = n.toCanvas(vp.visibleDocBox());
    if (v.empty())
        return;
    ctx.setFillColor(Color{70, 150, 240, 40});
    ctx.fillRect(v.x0, v.y0, v.x1 - v.x0, v.y1 - v.y0);
    ctx.setStrokeColor(Color{70, 150, 240});
    ctx.setLineWidth(1.5f);
    ctx.strokeRect(v.x0, v.y0, v.x1 - v.x0, v.y1 - v.y0);
}
