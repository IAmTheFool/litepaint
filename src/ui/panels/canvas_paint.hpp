#pragma once
#include <cmath>
#include "liteui.hpp"
#include "core/document/artwork.hpp"
#include "core/geometry/irect.hpp"
#include "core/viewport/viewport.hpp"
#include "ui/color_convert.hpp"
#include "state/view_options.hpp"
#include "ui/panels/canvas_overlay.hpp"
#include "ui/panels/checkerboard.hpp"
#include "ui/panels/canvas_view_aids.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/panels/page_texture.hpp"

// Drawing code for the canvas panel: everything that calls CanvasContext.
static_assert(kScrollbarSize == kScrollbarThickness,
              "core/viewport/viewport.hpp must use liteui's scrollbar thickness");

// Drawn over everything while a file is dragged over the canvas.
inline void drawDropOverlay(CanvasContext& ctx)
{
    const float w = ctx.width(), h = ctx.height();
    ctx.setFillColor(Color{0, 110, 200, 60});
    ctx.fillRect(0, 0, w, h);
    ctx.setStrokeColor(Color{60, 160, 255});
    ctx.setLineWidth(4);
    ctx.strokeRect(2, 2, w - 4, h - 4);
    ctx.setFillColor(Color{255, 255, 255});
    ctx.setFont("", 18);
    ctx.setTextAlign(TextAlign::Center);
    ctx.setTextBaseline(TextBaseline::Middle);
    ctx.fillText("Drop to open", w / 2, h / 2);
}

inline void drawScrollbars(CanvasContext& ctx, const Viewport& vp, const ViewGeometry& g)
{
    const float w = ctx.width(), h = ctx.height();
    const float bar = kScrollbarSize;
    const Color track{45, 45, 48}, thumb{110, 110, 115};
    if (g.vbar)
    {
        ctx.setFillColor(track);
        ctx.fillRect(w - bar, 0, bar, g.availH);
        const Thumb t = vp.verticalThumb(g);
        ctx.setFillColor(thumb);
        ctx.beginPath();
        ctx.roundRect(w - bar + 2, t.pos + 1, bar - 4, t.len - 2, 3);
        ctx.fill();
    }
    if (g.hbar)
    {
        ctx.setFillColor(track);
        ctx.fillRect(0, h - bar, g.availW, bar);
        const Thumb t = vp.horizontalThumb(g);
        ctx.setFillColor(thumb);
        ctx.beginPath();
        ctx.roundRect(t.pos + 1, h - bar + 2, t.len - 2, bar - 4, 3);
        ctx.fill();
    }
    if (g.vbar && g.hbar) // the corner where the two bars meet
    {
        ctx.setFillColor(track);
        ctx.fillRect(w - bar, h - bar, bar, bar);
    }
}

// The whole pixels of the picture that a canvas region (logical units) shows, one
// pixel more on every side for the filtered edge when zoomed out.
inline IRect pixelsUnder(const PageGeometry& pg, const DirtyRect& r)
{
    const IRect all{0, 0, static_cast<int>(std::lround(pg.pw / pg.k)), static_cast<int>(std::lround(pg.ph / pg.k))};
    // Kept in float and clamped before the int: a huge zoom must not overflow it.
    auto toPx = [&](float v, float origin) { return std::clamp((v - origin) / pg.k, -1.0f, 1.0e6f); };
    return all.intersect(IRect{static_cast<int>(std::floor(toPx(r.x, pg.ox))) - 1, static_cast<int>(std::floor(toPx(r.y, pg.oy))) - 1,
                               static_cast<int>(std::ceil(toPx(r.right(), pg.ox))) + 1, static_cast<int>(std::ceil(toPx(r.bottom(), pg.oy))) + 1});
}

// Backdrop, page, the picture's texture, the gridlines, the active tool's overlay,
// scrollbars, the thumbnail.
inline void paintCanvas(CanvasContext& ctx, const Viewport& vp, const Artwork& artwork, const PageTexture& texture,
                        const ToolOverlay& overlay, bool dropHover, const ViewOptions& options)
{
    const float w = ctx.width(), h = ctx.height();
    ctx.setFillColor(Color{30, 30, 30});
    ctx.fillRect(0, 0, w, h);

    const PageGeometry pg = pageGeometry(vp, artwork);
    const ViewGeometry& g = pg.view;
    const float k = pg.k, ox = pg.ox, oy = pg.oy, pw = pg.pw, ph = pg.ph;

    // A partial repaint (retained canvas) only has to show ctx.damage(); the visible
    // area of the page is all there is to reach otherwise.
    const DirtyRect area = ctx.isFullRepaint() ? DirtyRect{0, 0, g.availW, g.availH} : ctx.damage();

    // Everything is clipped to the visible area, so the page never draws over
    // the scrollbars.
    ctx.save();
    ctx.beginPath();
    ctx.rect(0, 0, g.availW, g.availH);
    ctx.clip();

    ctx.setFillColor(Color{0, 0, 0, 90}); // drop shadow
    ctx.fillRect(ox + 3, oy + 3, pw, ph);
    ctx.setFillColor(toColor(kPageColor)); // what shows if a texture could not be made
    ctx.fillRect(ox, oy, pw, ph);

    ctx.save(); // the picture, clipped to the page
    ctx.beginPath();
    ctx.rect(ox, oy, pw, ph);
    ctx.clip();
    if (texture.hasTransparency()) // transparent pixels show the checkerboard, not the white page
        drawCheckerboard(ctx, ox, oy, pw, ph, kCheckerCell, area);
    ctx.translate(ox, oy);
    ctx.scale(k, k);
    texture.draw(ctx, pixelsUnder(pg, area));
    ctx.restore();

    ctx.setStrokeColor(Color{90, 90, 95});
    ctx.setLineWidth(1);
    ctx.strokeRect(ox, oy, pw, ph);
    if (options.gridlines() && gridVisible(vp.zoom())) // over the picture, under what the tool draws
        drawGrid(ctx, pg, vp.dpr(), area, artwork.width(), artwork.height());
    drawToolOverlay(ctx, pg, overlay); // over the page and the margin, under the scrollbars
    ctx.restore();

    drawScrollbars(ctx, vp, g);
    if (options.thumbnail())
        drawNavigator(ctx, vp, artwork, texture, area);
    if (dropHover)
        drawDropOverlay(ctx);
}
