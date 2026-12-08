#pragma once
#include <cmath>
#include <optional>
#include "liteui.hpp"
#include "core/document/changed_region.hpp"
#include "core/document/drawing.hpp"
#include "core/viewport/viewport.hpp"
#include "core/geometry/smoothing.hpp"
#include "ui/color_convert.hpp"
#include "ui/panels/page_geometry.hpp"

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

// The colour a stroke is painted with. This is the one place that decides how
// StrokeMode::Erase looks: it paints the page colour. liteui can composite with
// CompositeOp::DestinationOut, but the page and its backdrop share one surface
// (so it would cut through to the backdrop) and the Windows backend only has
// SourceOver, Copy and Lighter. Real transparency needs the strokes drawn into
// their own layer first; change it here when that exists.
inline Color paintColor(const Stroke& st)
{
    return toColor(st.mode == StrokeMode::Erase ? kPageColor : st.color);
}

// One stroke in document units; the caller has already set up the
// translate/scale that maps them onto the page.
inline void drawStroke(CanvasContext& ctx, const Stroke& st)
{
    if (st.pts.empty())
        return;
    if (st.pts.size() == 1)
    {
        ctx.beginPath();
        ctx.arc(st.pts[0].x, st.pts[0].y, st.width / 2.0f, 0, 6.2831853f);
        ctx.setFillColor(paintColor(st));
        ctx.fill();
        return;
    }
    // The stored points are replayed as a smooth path (see core/geometry/smoothing.hpp).
    struct CtxSink
    {
        CanvasContext& c;
        void moveTo(Point p) { c.moveTo(p.x, p.y); }
        void lineTo(Point p) { c.lineTo(p.x, p.y); }
        void quadTo(Point control, Point to) { c.quadraticCurveTo(control.x, control.y, to.x, to.y); }
    };
    ctx.beginPath();
    CtxSink sink{ctx};
    smoothPath(st.pts, sink);
    ctx.setStrokeColor(paintColor(st));
    ctx.setLineWidth(st.width);
    ctx.setLineCap(LineCap::Round);
    ctx.setLineJoin(LineJoin::Round);
    ctx.stroke();
}

// True when `st` cannot touch `area` (document units). The stroke's box is
// grown by half its width (caps and joins) plus `aa`, the antialiasing fringe.
inline bool strokeOutside(const Stroke& st, const Bounds& area, float aa)
{
    const auto b = pointsBounds(st.pts, 0, st.width / 2.0f + aa);
    return !b || b->x1 < area.x0 || b->x0 > area.x1 || b->y1 < area.y0 || b->y0 > area.y1;
}

// Replays every stroke, oldest first. With `only` set (a partial repaint of a
// retained canvas) strokes that cannot reach that region (document units) are
// skipped: the clip would hide them anyway, so this saves building their paths.
inline void drawStrokes(CanvasContext& ctx, const Drawing& drawing, const std::optional<Bounds>& only = {},
                        float aa = 0.0f)
{
    for (const Stroke& st : drawing.strokes())
        if (!only || !strokeOutside(st, *only, aa))
            drawStroke(ctx, st);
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

// Backdrop, page, strokes, the tool's live preview (may be null), scrollbars.
inline void paintCanvas(CanvasContext& ctx, const Viewport& vp, const Drawing& drawing,
                        const Stroke* preview, bool dropHover)
{
    const float w = ctx.width(), h = ctx.height();
    ctx.setFillColor(Color{30, 30, 30});
    ctx.fillRect(0, 0, w, h);

    const PageGeometry pg = pageGeometry(vp, drawing);
    const ViewGeometry& g = pg.view;
    const float k = pg.k, ox = pg.ox, oy = pg.oy, pw = pg.pw, ph = pg.ph;

    // A partial repaint (retained canvas) only has to show ctx.damage(): in
    // document units, that is all the strokes have to reach.
    std::optional<Bounds> only;
    if (!ctx.isFullRepaint())
    {
        const DirtyRect r = ctx.damage();
        only = Bounds{(r.x - ox) / k, (r.y - oy) / k, (r.right() - ox) / k, (r.bottom() - oy) / k};
    }

    // Everything is clipped to the visible area, so the page never draws over
    // the scrollbars.
    ctx.save();
    ctx.beginPath();
    ctx.rect(0, 0, g.availW, g.availH);
    ctx.clip();

    ctx.setFillColor(Color{0, 0, 0, 90}); // drop shadow
    ctx.fillRect(ox + 3, oy + 3, pw, ph);
    ctx.setFillColor(toColor(kPageColor));
    ctx.fillRect(ox, oy, pw, ph);

    ctx.save(); // strokes, clipped to the page
    ctx.beginPath();
    ctx.rect(ox, oy, pw, ph);
    ctx.clip();
    ctx.translate(ox, oy);
    ctx.scale(k, k);
    drawStrokes(ctx, drawing, only, 1.0f / k);
    if (preview)
        drawStroke(ctx, *preview);
    ctx.restore();

    ctx.setStrokeColor(Color{90, 90, 95});
    ctx.setLineWidth(1);
    ctx.strokeRect(ox, oy, pw, ph);
    ctx.restore();

    drawScrollbars(ctx, vp, g);
    if (dropHover)
        drawDropOverlay(ctx);
}
