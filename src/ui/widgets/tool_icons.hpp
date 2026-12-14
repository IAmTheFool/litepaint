#pragma once
#include "liteui.hpp"

// Glyphs for the tool strip, drawn into a w x h canvas with the path API.

// A pencil pointing to the lower left.
inline void drawPenIcon(CanvasContext& ctx, float w, float h)
{
    ctx.save();
    ctx.translate(w / 2, h / 2);
    ctx.rotate(0.7853982f); // 45 degrees: the tip ends up at the lower left
    const float bw = w * 0.14f; // half the body width
    ctx.setFillColor(Color{235, 235, 235});
    ctx.fillRect(-bw, -h * 0.44f, bw * 2, h * 0.64f); // body
    ctx.beginPath();                                   // sharpened tip
    ctx.moveTo(-bw, h * 0.20f);
    ctx.lineTo(bw, h * 0.20f);
    ctx.lineTo(0, h * 0.46f);
    ctx.closePath();
    ctx.setFillColor(Color{245, 166, 35});
    ctx.fill();
    ctx.restore();
}

// A block eraser, tilted.
inline void drawEraserIcon(CanvasContext& ctx, float w, float h)
{
    ctx.save();
    ctx.translate(w / 2, h / 2);
    ctx.rotate(-0.6f);
    const float rw = w * 0.30f, rh = h * 0.20f; // half sizes
    ctx.beginPath();
    ctx.roundRect(-rw, -rh, rw * 2, rh * 2, 3);
    ctx.setFillColor(Color{230, 120, 170});
    ctx.fill();
    ctx.setFillColor(Color{235, 235, 235}); // the worn end
    ctx.fillRect(-rw, -rh, rw * 0.9f, rh * 2);
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.beginPath();
    ctx.roundRect(-rw, -rh, rw * 2, rh * 2, 3);
    ctx.stroke();
    ctx.restore();
}

// A diagonal line.
inline void drawLineIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(2.5f);
    ctx.setLineCap(LineCap::Round);
    ctx.beginPath();
    ctx.moveTo(w * 0.15f, h * 0.85f);
    ctx.lineTo(w * 0.85f, h * 0.15f);
    ctx.stroke();
}

// A rectangle outline.
inline void drawRectIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(2);
    ctx.strokeRect(w * 0.12f, h * 0.24f, w * 0.76f, h * 0.52f);
}

// Four arrows pointing outward: "move the view".
inline void drawSelectIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.setLineDash({3, 3});
    ctx.strokeRect(w * 0.15f, h * 0.22f, w * 0.70f, h * 0.56f);
    ctx.setLineDash({});
}

// A capital T with its serifs.
inline void drawTextIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.8f);
    ctx.beginPath();
    ctx.moveTo(w * 0.22f, h * 0.32f);
    ctx.lineTo(w * 0.22f, h * 0.20f);
    ctx.lineTo(w * 0.78f, h * 0.20f);
    ctx.lineTo(w * 0.78f, h * 0.32f);
    ctx.moveTo(w * 0.50f, h * 0.20f);
    ctx.lineTo(w * 0.50f, h * 0.80f);
    ctx.moveTo(w * 0.38f, h * 0.80f);
    ctx.lineTo(w * 0.62f, h * 0.80f);
    ctx.stroke();
}

inline void drawFreeSelectIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.setLineDash({3, 3});
    ctx.beginPath();
    ctx.moveTo(w * 0.20f, h * 0.35f);
    ctx.lineTo(w * 0.55f, h * 0.18f);
    ctx.lineTo(w * 0.82f, h * 0.45f);
    ctx.lineTo(w * 0.62f, h * 0.80f);
    ctx.lineTo(w * 0.45f, h * 0.55f);
    ctx.lineTo(w * 0.18f, h * 0.72f);
    ctx.lineTo(w * 0.20f, h * 0.35f);
    ctx.stroke();
    ctx.setLineDash({});
}

inline void drawHandIcon(CanvasContext& ctx, float w, float h)
{
    const float cx = w / 2, cy = h / 2, r = w * 0.40f, a = w * 0.15f;
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(2);
    ctx.setLineCap(LineCap::Round);
    ctx.setLineJoin(LineJoin::Round);
    ctx.beginPath();
    ctx.moveTo(cx - r, cy);
    ctx.lineTo(cx + r, cy);
    ctx.moveTo(cx, cy - r);
    ctx.lineTo(cx, cy + r);
    ctx.moveTo(cx + r - a, cy - a); // right head
    ctx.lineTo(cx + r, cy);
    ctx.lineTo(cx + r - a, cy + a);
    ctx.moveTo(cx - r + a, cy - a); // left head
    ctx.lineTo(cx - r, cy);
    ctx.lineTo(cx - r + a, cy + a);
    ctx.moveTo(cx - a, cy + r - a); // bottom head
    ctx.lineTo(cx, cy + r);
    ctx.lineTo(cx + a, cy + r - a);
    ctx.moveTo(cx - a, cy - r + a); // top head
    ctx.lineTo(cx, cy - r);
    ctx.lineTo(cx + a, cy - r + a);
    ctx.stroke();
}
