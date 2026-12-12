#pragma once
#include "liteui.hpp"

// Glyphs of the basic tools (Pencil, Fill with color, Pick color, Magnifier), drawn
// into a w x h canvas with the path API, in the same light grey as tool_icons.hpp.

// A sharp pencil pointing to the lower left, thinner than the pen's, with a metal
// band: "one pixel, hard edge".
inline void drawPencilIcon(CanvasContext& ctx, float w, float h)
{
    ctx.save();
    ctx.translate(w / 2, h / 2);
    ctx.rotate(0.7853982f);
    const float bw = w * 0.10f;
    ctx.setFillColor(Color{250, 215, 90});
    ctx.fillRect(-bw, -h * 0.42f, bw * 2, h * 0.50f); // body
    ctx.setFillColor(Color{170, 170, 178});
    ctx.fillRect(-bw, -h * 0.42f, bw * 2, h * 0.08f); // band
    ctx.beginPath();                                   // wood of the tip
    ctx.moveTo(-bw, h * 0.08f);
    ctx.lineTo(bw, h * 0.08f);
    ctx.lineTo(0, h * 0.40f);
    ctx.closePath();
    ctx.setFillColor(Color{235, 200, 150});
    ctx.fill();
    ctx.beginPath();                                   // the lead
    ctx.moveTo(-bw * 0.35f, h * 0.31f);
    ctx.lineTo(bw * 0.35f, h * 0.31f);
    ctx.lineTo(0, h * 0.40f);
    ctx.closePath();
    ctx.setFillColor(Color{60, 60, 65});
    ctx.fill();
    ctx.restore();
}

// A tipped paint bucket with a drop of paint falling from its corner.
inline void drawFillIcon(CanvasContext& ctx, float w, float h)
{
    ctx.save();
    ctx.translate(w * 0.46f, h * 0.46f);
    ctx.rotate(-0.55f);
    const float bw = w * 0.26f, bh = h * 0.26f;
    ctx.beginPath(); // the bucket
    ctx.moveTo(-bw, -bh * 0.5f);
    ctx.lineTo(bw, -bh * 0.5f);
    ctx.lineTo(bw * 0.7f, bh);
    ctx.lineTo(-bw * 0.7f, bh);
    ctx.closePath();
    ctx.setFillColor(Color{120, 170, 235});
    ctx.fill();
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.6f);
    ctx.stroke();
    ctx.beginPath(); // the handle
    ctx.moveTo(-bw, -bh * 0.5f);
    ctx.lineTo(0, -bh * 1.5f);
    ctx.lineTo(bw, -bh * 0.5f);
    ctx.stroke();
    ctx.restore();
    ctx.setFillColor(Color{120, 170, 235}); // the drop
    ctx.beginPath();
    ctx.ellipse(w * 0.80f, h * 0.74f, w * 0.07f, h * 0.10f, 0, 0, 6.2831853f);
    ctx.fill();
}

// An eyedropper pointing to the lower left.
inline void drawPickerIcon(CanvasContext& ctx, float w, float h)
{
    ctx.save();
    ctx.translate(w / 2, h / 2);
    ctx.rotate(0.7853982f);
    const float tw = w * 0.09f;
    ctx.setFillColor(Color{235, 235, 235});
    ctx.beginPath(); // the rubber bulb
    ctx.roundRect(-tw * 1.6f, -h * 0.46f, tw * 3.2f, h * 0.20f, 3);
    ctx.fill();
    ctx.setFillColor(Color{190, 200, 215});
    ctx.fillRect(-tw * 2.1f, -h * 0.28f, tw * 4.2f, h * 0.06f); // the collar
    ctx.setFillColor(Color{200, 225, 245});
    ctx.fillRect(-tw, -h * 0.22f, tw * 2, h * 0.40f); // the glass tube
    ctx.beginPath();                                  // the tip
    ctx.moveTo(-tw, h * 0.18f);
    ctx.lineTo(tw, h * 0.18f);
    ctx.lineTo(0, h * 0.44f);
    ctx.closePath();
    ctx.setFillColor(Color{120, 170, 235});
    ctx.fill();
    ctx.restore();
}

// A magnifying glass with a plus in the lens.
inline void drawMagnifierIcon(CanvasContext& ctx, float w, float h)
{
    const float cx = w * 0.42f, cy = h * 0.42f, r = w * 0.28f;
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(2.2f);
    ctx.setLineCap(LineCap::Round);
    ctx.beginPath();
    ctx.ellipse(cx, cy, r, r, 0, 0, 6.2831853f);
    ctx.stroke();
    ctx.setLineWidth(3.4f); // the handle
    ctx.beginPath();
    ctx.moveTo(cx + r * 0.72f, cy + r * 0.72f);
    ctx.lineTo(w * 0.86f, h * 0.86f);
    ctx.stroke();
    ctx.setLineWidth(1.6f); // the plus
    ctx.beginPath();
    ctx.moveTo(cx - r * 0.5f, cy);
    ctx.lineTo(cx + r * 0.5f, cy);
    ctx.moveTo(cx, cy - r * 0.5f);
    ctx.lineTo(cx, cy + r * 0.5f);
    ctx.stroke();
}

// A line bent into an S-shaped curve.
inline void drawCurveIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(2.5f);
    ctx.setLineCap(LineCap::Round);
    ctx.beginPath();
    ctx.moveTo(w * 0.12f, h * 0.80f);
    ctx.bezierCurveTo(w * 0.30f, h * 0.05f, w * 0.70f, h * 0.95f, w * 0.88f, h * 0.20f);
    ctx.stroke();
}

// An irregular five-sided outline.
inline void drawPolygonIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(2.0f);
    ctx.setLineJoin(LineJoin::Round);
    ctx.beginPath();
    ctx.moveTo(w * 0.18f, h * 0.72f);
    ctx.lineTo(w * 0.12f, h * 0.35f);
    ctx.lineTo(w * 0.50f, h * 0.12f);
    ctx.lineTo(w * 0.88f, h * 0.38f);
    ctx.lineTo(w * 0.70f, h * 0.84f);
    ctx.closePath();
    ctx.stroke();
}
