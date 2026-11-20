// A tiny MS-Paint-style app: a color palette, three brush sizes, a clear
// button, save/open buttons, and a fixed-size "document" page you draw on.
//
// The view works like the imageviewer example: ONE Canvas fills everything
// under the toolbars, and the canvas draws everything itself — the dark
// backdrop, the page, the strokes and the scrollbars. Zoom and scrolling are
// plain state (zoom, scrollX, scrollY) rather than a scrollable viewport:
//   - mouse wheel zooms, anchored at the pointer (the point under the cursor
//     stays put); a trackpad zooms continuously
//   - the page is centered while it fits, and scrolls when it doesn't
//   - middle- or right-button drag pans (the left button draws)
//   - drag a scrollbar thumb, or click its track to page up/down/left/right
//   - Ctrl+= / Ctrl+- zoom, Ctrl+1 = 100%, Ctrl+0 = fit
//   - drop a .litepaint file on the window to open it
//
// All drawing state (the list of strokes, current color/size) lives in
// `PaintState` below and is captured by reference into the view tree's
// lambdas. The canvas never keeps its own picture between mouse moves —
// every redraw just replays `state.strokes` from scratch (see paintPaint).
//
// Save/Open persist that same stroke list to/from a tiny custom text
// format (see saveDocument/loadDocument below) rather than pixels, so a
// saved file re-opens at full quality at any zoom.
//
// Input uses liteui's DOM-style pointer events (onPointerDown / onPointerMove
// / onPointerUp / onPointerCancel / onWheel on the Canvas), so mouse, pen and
// touch all draw with the same code.

// liteui is a single-header library: exactly one .cpp must define
// LITEUI_IMPLEMENTATION before including it (this is that .cpp).
#define LITEUI_IMPLEMENTATION
#include "liteui.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace
{
  // The document ("page") size, in fixed document units. Strokes are stored in
  // these units, so save/open is independent of zoom and display scale.
  constexpr float kDocW = 816.0f;
  constexpr float kDocH = 1056.0f;
  constexpr float kMargin = 24.0f; // backdrop visible around the page (logical)

  constexpr float kMinZoom = 0.05f;
  constexpr float kMaxZoom = 32.0f;
  constexpr float kZoomStep = 1.1f;    // per wheel notch
  constexpr float kButtonStep = 1.25f; // per -/+ button or shortcut
  constexpr float kBar = kScrollbarThickness;
  constexpr float kMinThumb = 24.0f;

  // Magic header written/checked by saveDocument/loadDocument, so an open
  // on a garbage/unrelated file fails cleanly instead of parsing nonsense.
  constexpr const char *kFileMagic = "LITEPAINT1";

  struct Point
  {
    float x, y;
  };

  struct Stroke
  {
    std::vector<Point> pts;
    Color color;
    float width;
  };

  struct PaintState
  {
    // ---- Document ------------------------------------------------------
    std::vector<Stroke> strokes;
    Color currentColor{20, 20, 20, 255};
    float currentWidth = 4.0f;
    std::string title = "Untitled";

    // A short-lived message (open/save results) shown in place of the zoom
    // readout in the first toolbar.
    std::string notice;
    std::chrono::steady_clock::time_point noticeUntil{};

    // ---- View ----------------------------------------------------------
    // Zoom is measured in DEVICE pixels: 1.0 = one document unit per physical
    // screen pixel, whatever the display scale. Geometry, scrolling and all
    // drawing coordinates below are in logical units, so one document unit is
    // zoom / dpr logical units wide (see pxScale()).
    float zoom = 1.0f;
    // Device pixels per logical unit, learned from the Canvas on every paint
    // (CanvasContext::devicePixelRatio()): 1 on a 96-dpi display, 2 on 200%...
    float dpr = 1.0f;
    bool dprKnown = false; // false until the first paint has reported it
    // Top-left of the visible part, in zoomed-content logical units. Only
    // meaningful on an axis where the zoomed page is larger than the view.
    float scrollX = 0, scrollY = 0;
    float viewW = 0, viewH = 0; // canvas size, updated from onLayout
    bool needFit = true;        // fit once the view size is known
    bool dirty = true;          // the Canvas must repaint
    bool dropHover = false;     // a file is being dragged over the canvas

    // ---- Pointer interaction -------------------------------------------
    // The stroke being drawn. A press captures the pointer, so moves and the
    // release keep arriving even when the pointer leaves the canvas;
    // remembering which pointer started the stroke keeps a second finger (or a
    // hovering pen) from scribbling into it.
    bool drawing = false;
    uint32_t activePointer = 0;

    enum class Drag
    {
      None,
      Pan,
      VThumb,
      HThumb
    } drag = Drag::None;
    MouseButton panButton = MouseButton::None; // button that started a Pan
    float dragX = 0, dragY = 0;                // pointer at press
    float dragScrollX = 0, dragScrollY = 0;    // scroll at press
  };

  void markDirty(PaintState &s) { s.dirty = true; }

  // Logical units covered by one document unit at the current zoom.
  float pxScale(const PaintState &s) { return s.zoom / s.dpr; }

  // Sizes derived from the state: where the page sits and how far it scrolls.
  // The scrollable content is the page plus kMargin on every side.
  struct Geometry
  {
    float cw = 0, ch = 0; // zoomed content size (page + margins)
    bool vbar = false, hbar = false;
    float availW = 0, availH = 0; // view minus the scrollbars showing
    float offX = 0, offY = 0;     // centering offset on an axis that fits
    float maxX = 0, maxY = 0;     // largest scroll offset
  };

  Geometry geometry(const PaintState &s)
  {
    Geometry g;
    g.cw = kDocW * pxScale(s) + 2.0f * kMargin;
    g.ch = kDocH * pxScale(s) + 2.0f * kMargin;
    g.availW = s.viewW;
    g.availH = s.viewH;
    // A bar eats space on the other axis, which can make that bar necessary
    // too, so settle it in two passes. 0.5 px of slack avoids a bar
    // appearing from float rounding when the page exactly fits.
    for (int pass = 0; pass < 2; ++pass)
    {
      g.availW = std::max(0.0f, s.viewW - (g.vbar ? kBar : 0.0f));
      g.availH = std::max(0.0f, s.viewH - (g.hbar ? kBar : 0.0f));
      g.hbar = g.cw > g.availW + 0.5f;
      g.vbar = g.ch > g.availH + 0.5f;
    }
    g.availW = std::max(0.0f, s.viewW - (g.vbar ? kBar : 0.0f));
    g.availH = std::max(0.0f, s.viewH - (g.hbar ? kBar : 0.0f));
    g.maxX = std::max(0.0f, g.cw - g.availW);
    g.maxY = std::max(0.0f, g.ch - g.availH);
    g.offX = std::max(0.0f, (g.availW - g.cw) / 2.0f);
    g.offY = std::max(0.0f, (g.availH - g.ch) / 2.0f);
    return g;
  }

  void clampScroll(PaintState &s)
  {
    Geometry g = geometry(s);
    s.scrollX = std::clamp(s.scrollX, 0.0f, g.maxX);
    s.scrollY = std::clamp(s.scrollY, 0.0f, g.maxY);
  }

  // Canvas-local position -> document units. Mirrors where paintPaint puts the
  // page (ignoring the device-pixel rounding it applies, which is < 1 px).
  Point toDoc(const PaintState &s, float x, float y)
  {
    Geometry g = geometry(s);
    const float k = pxScale(s);
    return {(x + s.scrollX - g.offX - kMargin) / k,
            (y + s.scrollY - g.offY - kMargin) / k};
  }

  // Changes the zoom so that the document point under the canvas-local
  // position (ax, ay) stays under it. An axis on which the page fits stays
  // centered by itself (its scroll is clamped to 0).
  void zoomAbout(PaintState &s, float newZoom, float ax, float ay)
  {
    Geometry a = geometry(s);
    // Keep the anchor inside the visible area, so a pointer over a scrollbar
    // or the edge still behaves sensibly.
    ax = std::clamp(ax, 0.0f, a.availW);
    ay = std::clamp(ay, 0.0f, a.availH);
    // Document point under the anchor. offX is 0 on an overflowing axis and
    // scrollX is 0 on a fitting one, so one formula covers both. It may lie
    // outside the page when the pointer is over the margin.
    float dx = (s.scrollX + ax - a.offX - kMargin) / pxScale(s);
    float dy = (s.scrollY + ay - a.offY - kMargin) / pxScale(s);

    s.zoom = std::clamp(newZoom, kMinZoom, kMaxZoom);

    Geometry b = geometry(s);
    s.scrollX = dx * pxScale(s) + kMargin - (ax - b.offX);
    s.scrollY = dy * pxScale(s) + kMargin - (ay - b.offY);
    clampScroll(s);
    markDirty(s);
  }

  // Zooms about the middle of the visible area (buttons and shortcuts).
  void zoomAboutCenter(PaintState &s, float newZoom)
  {
    Geometry g = geometry(s);
    zoomAbout(s, newZoom, g.availW / 2.0f, g.availH / 2.0f);
  }

  // Wheel zoom. WheelEvent already carries the canvas-local pointer position,
  // so the zoom anchors there without tracking hover state. A notched wheel
  // steps by kZoomStep per event; a trackpad (precise) zooms continuously in
  // proportion to the pixel delta. +dy = wheel down = zoom out.
  void zoomWithWheel(PaintState &s, const WheelEvent &e)
  {
    if (e.dy == 0.0f)
      return;
    float factor = e.precise ? std::pow(kZoomStep, -e.dy / 40.0f)
                             : (e.dy < 0 ? kZoomStep : 1.0f / kZoomStep);
    zoomAbout(s, s.zoom * factor, e.x, e.y);
  }

  // Shrinks the page to fit the view (never enlarges past 100%).
  void fitToView(PaintState &s)
  {
    if (s.viewW <= 0 || s.viewH <= 0)
      return;
    // The view is viewW x viewH logical units = viewW*dpr x viewH*dpr device
    // pixels, and zoom is in device pixels.
    float fit = std::min({1.0f,
                          (s.viewW - 2.0f * kMargin) * s.dpr / kDocW,
                          (s.viewH - 2.0f * kMargin) * s.dpr / kDocH});
    s.zoom = std::max(kMinZoom, fit);
    s.scrollX = s.scrollY = 0;
    s.needFit = false;
    markDirty(s);
  }

  std::string baseName(const std::string &path)
  {
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
  }

  void setNotice(PaintState &s, std::string msg)
  {
    s.notice = std::move(msg);
    s.noticeUntil = std::chrono::steady_clock::now() + std::chrono::seconds(4);
  }

  // ---------------- Save / Open ----------------
  //
  // Plain whitespace-separated text, one stroke per block:
  //   LITEPAINT1
  //   <strokeCount>
  //   <r> <g> <b> <a> <width> <pointCount>
  //   <x> <y>
  //   <x> <y>
  //   ...
  // repeated per stroke. Coordinates are stored in fixed document units
  // (not scaled by zoom), matching what the pointer handlers store in
  // state.strokes — so a save/open round-trip is zoom-independent.

  bool saveDocument(const PaintState &state, const std::string &path)
  {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
      return false;
    out << kFileMagic << "\n";
    out << state.strokes.size() << "\n";
    for (const Stroke &s : state.strokes)
    {
      out << static_cast<int>(s.color.r) << ' ' << static_cast<int>(s.color.g)
          << ' ' << static_cast<int>(s.color.b) << ' '
          << static_cast<int>(s.color.a) << ' ' << s.width << ' ' << s.pts.size()
          << "\n";
      for (const Point &p : s.pts)
        out << p.x << ' ' << p.y << "\n";
    }
    return static_cast<bool>(out);
  }

  bool loadDocument(PaintState &state, const std::string &path)
  {
    std::ifstream in(path, std::ios::binary);
    if (!in)
      return false;

    std::string magic;
    if (!(in >> magic) || magic != kFileMagic)
      return false;

    size_t strokeCount = 0;
    if (!(in >> strokeCount))
      return false;

    std::vector<Stroke> loaded;
    loaded.reserve(strokeCount);
    for (size_t i = 0; i < strokeCount; ++i)
    {
      int r = 0, g = 0, b = 0, a = 255;
      float width = 1.0f;
      size_t pointCount = 0;
      if (!(in >> r >> g >> b >> a >> width >> pointCount))
        return false;

      Stroke s;
      s.color = Color{static_cast<uint8_t>(std::clamp(r, 0, 255)),
                      static_cast<uint8_t>(std::clamp(g, 0, 255)),
                      static_cast<uint8_t>(std::clamp(b, 0, 255)),
                      static_cast<uint8_t>(std::clamp(a, 0, 255))};
      s.width = width;
      s.pts.reserve(pointCount);
      for (size_t j = 0; j < pointCount; ++j)
      {
        Point p;
        if (!(in >> p.x >> p.y))
          return false;
        s.pts.push_back(p);
      }
      loaded.push_back(std::move(s));
    }

    state.strokes = std::move(loaded);
    state.drawing = false;
    markDirty(state);
    return true;
  }

  void openPath(PaintState &state, const std::string &path)
  {
    if (loadDocument(state, path))
    {
      state.title = baseName(path);
      setNotice(state, "Opened " + state.title);
    }
    else
    {
      setNotice(state, "Could not open " + baseName(path));
    }
  }

  // ---- File drop -------------------------------------------------------------
  // Runs on the UI thread, inside the OS drag-and-drop call. The drop is
  // always a copy: the file is only read.

  void dragHover(PaintState &s, bool on)
  {
    if (s.dropHover != on)
    {
      s.dropHover = on;
      markDirty(s);
    }
  }

  void openDropped(PaintState &s, const DropEvent &e)
  {
    dragHover(s, false);
    if (e.paths.empty())
    {
      setNotice(s, "Drop a .litepaint file, not text");
      return;
    }
    // Several files: open the first one that loads.
    for (const std::string &p : e.paths)
    {
      if (loadDocument(s, p))
      {
        s.title = baseName(p);
        setNotice(s, "Opened " + s.title);
        return;
      }
    }
    setNotice(s, "Could not open the dropped file");
  }

  // ---------------- Stroke building (pointer-event helpers) ----------------

  // Start a new stroke at a canvas-local point.
  void beginStroke(PaintState &s, const PointerEvent &e)
  {
    s.drawing = true;
    s.activePointer = e.pointerId;
    Point p = toDoc(s, e.x, e.y);
    s.strokes.push_back(Stroke{{p}, s.currentColor, s.currentWidth});
    markDirty(s);
  }

  // Append a canvas-local point to the stroke in progress, skipping points
  // closer than ~1.5 screen pixels to the previous one.
  void extendStroke(PaintState &s, float x, float y)
  {
    if (s.strokes.empty())
      return;
    auto &pts = s.strokes.back().pts;
    Point p = toDoc(s, x, y);
    if (!pts.empty())
    {
      float dx = p.x - pts.back().x, dy = p.y - pts.back().y;
      float minDist = 1.5f / pxScale(s);
      if (dx * dx + dy * dy < minDist * minDist)
        return;
    }
    pts.push_back(p);
    markDirty(s);
  }

  void endStroke(PaintState &s)
  {
    s.drawing = false;
    s.activePointer = 0;
  }

  // ---------------- Scrollbars, panning ----------------

  // Scrollbar thumb along a track of length `track` for content of length
  // `content` scrolled by `scroll` (0..maxScroll).
  struct Thumb
  {
    float pos, len;
  };
  Thumb thumbFor(float track, float content, float scroll, float maxScroll)
  {
    float len = std::clamp(track * track / std::max(1.0f, content), kMinThumb, track);
    float pos = maxScroll > 0 ? scroll / maxScroll * (track - len) : 0.0f;
    return {pos, len};
  }

  // A press on a scrollbar starts a thumb drag (or pages on the track).
  // Returns true if the press landed on a scrollbar and was consumed.
  bool pressOnScrollbar(PaintState &s, float x, float y)
  {
    Geometry g = geometry(s);
    if (g.vbar && x >= s.viewW - kBar && y < g.availH)
    {
      Thumb t = thumbFor(g.availH, g.ch, s.scrollY, g.maxY);
      if (y >= t.pos && y <= t.pos + t.len)
      {
        s.drag = PaintState::Drag::VThumb;
        s.dragY = y;
        s.dragScrollY = s.scrollY;
      }
      else // click on the track: one page up/down
      {
        s.scrollY += (y < t.pos ? -g.availH : g.availH);
        clampScroll(s);
        markDirty(s);
      }
      return true;
    }
    if (g.hbar && y >= s.viewH - kBar && x < g.availW)
    {
      Thumb t = thumbFor(g.availW, g.cw, s.scrollX, g.maxX);
      if (x >= t.pos && x <= t.pos + t.len)
      {
        s.drag = PaintState::Drag::HThumb;
        s.dragX = x;
        s.dragScrollX = s.scrollX;
      }
      else
      {
        s.scrollX += (x < t.pos ? -g.availW : g.availW);
        clampScroll(s);
        markDirty(s);
      }
      return true;
    }
    return false;
  }

  void beginPan(PaintState &s, float x, float y, MouseButton b)
  {
    s.drag = PaintState::Drag::Pan;
    s.panButton = b;
    s.dragX = x;
    s.dragY = y;
    s.dragScrollX = s.scrollX;
    s.dragScrollY = s.scrollY;
  }

  void dragTo(PaintState &s, float x, float y)
  {
    if (s.drag == PaintState::Drag::None)
      return;
    Geometry g = geometry(s);
    switch (s.drag)
    {
    case PaintState::Drag::Pan:
      s.scrollX = s.dragScrollX - (x - s.dragX);
      s.scrollY = s.dragScrollY - (y - s.dragY);
      break;
    case PaintState::Drag::VThumb:
    {
      Thumb t = thumbFor(g.availH, g.ch, s.scrollY, g.maxY);
      float range = g.availH - t.len;
      if (range > 0)
        s.scrollY = s.dragScrollY + (y - s.dragY) / range * g.maxY;
      break;
    }
    case PaintState::Drag::HThumb:
    {
      Thumb t = thumbFor(g.availW, g.cw, s.scrollX, g.maxX);
      float range = g.availW - t.len;
      if (range > 0)
        s.scrollX = s.dragScrollX + (x - s.dragX) / range * g.maxX;
      break;
    }
    default:
      break;
    }
    clampScroll(s);
    markDirty(s);
  }

  // ---------------- Painting ----------------

  // Drawn over everything while a file is dragged over the canvas.
  void drawDropOverlay(const PaintState &s, CanvasContext &ctx)
  {
    if (!s.dropHover)
      return;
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

  void drawStrokes(CanvasContext &ctx, const PaintState &s)
  {
    for (const Stroke &st : s.strokes)
    {
      if (st.pts.empty())
        continue;
      if (st.pts.size() == 1)
      {
        ctx.beginPath();
        ctx.arc(st.pts[0].x, st.pts[0].y, st.width / 2.0f, 0, 6.2831853f);
        ctx.setFillColor(st.color);
        ctx.fill();
        continue;
      }
      ctx.beginPath();
      ctx.moveTo(st.pts[0].x, st.pts[0].y);
      for (size_t i = 1; i < st.pts.size(); ++i)
        ctx.lineTo(st.pts[i].x, st.pts[i].y);
      ctx.setStrokeColor(st.color);
      ctx.setLineWidth(st.width);
      ctx.setLineCap(LineCap::Round);
      ctx.setLineJoin(LineJoin::Round);
      ctx.stroke();
    }
  }

  void paintPaint(PaintState &s, CanvasContext &ctx)
  {
    // Learn the display scale. It is only known here (not in onLayout), so on
    // the first paint, or after the window moves to a monitor with another
    // scale, adapt: keep the same document point scrolled into view, and redo
    // a pending fit now that the view's size in device pixels is known.
    const float dpr = ctx.devicePixelRatio();
    if (!s.dprKnown || dpr != s.dpr)
    {
      const float r = s.dpr / dpr; // logical size of the page scales by this
      s.scrollX *= r;
      s.scrollY *= r;
      s.dpr = dpr;
      s.dprKnown = true;
      if (s.needFit)
        fitToView(s);
      clampScroll(s);
    }

    const float w = ctx.width(), h = ctx.height();
    ctx.setFillColor(Color{30, 30, 30});
    ctx.fillRect(0, 0, w, h);

    Geometry g = geometry(s);
    const float k = pxScale(s);

    // Page origin. Rounded in DEVICE pixels (not logical units) so a 100%
    // page lands exactly on the pixel grid at any display scale, including
    // fractional ones like 125% / 150%.
    const float d = s.dpr;
    const float ox = (std::floor(g.offX * d) - std::round(s.scrollX * d)) / d + kMargin;
    const float oy = (std::floor(g.offY * d) - std::round(s.scrollY * d)) / d + kMargin;
    const float pw = kDocW * k, ph = kDocH * k;

    // Everything is clipped to the visible area, so the page never draws over
    // the scrollbars.
    ctx.save();
    ctx.beginPath();
    ctx.rect(0, 0, g.availW, g.availH);
    ctx.clip();

    // Drop shadow + page.
    ctx.setFillColor(Color{0, 0, 0, 90});
    ctx.fillRect(ox + 3, oy + 3, pw, ph);
    ctx.setFillColor(Color{255, 255, 255});
    ctx.fillRect(ox, oy, pw, ph);

    // Strokes, clipped to the page.
    ctx.save();
    ctx.beginPath();
    ctx.rect(ox, oy, pw, ph);
    ctx.clip();
    ctx.translate(ox, oy);
    ctx.scale(k, k);
    drawStrokes(ctx, s);
    ctx.restore();

    ctx.setStrokeColor(Color{90, 90, 95});
    ctx.setLineWidth(1);
    ctx.strokeRect(ox, oy, pw, ph);
    ctx.restore();

    const Color track{45, 45, 48}, thumb{110, 110, 115};
    if (g.vbar)
    {
      ctx.setFillColor(track);
      ctx.fillRect(w - kBar, 0, kBar, g.availH);
      Thumb t = thumbFor(g.availH, g.ch, s.scrollY, g.maxY);
      ctx.setFillColor(thumb);
      ctx.beginPath();
      ctx.roundRect(w - kBar + 2, t.pos + 1, kBar - 4, t.len - 2, 3);
      ctx.fill();
    }
    if (g.hbar)
    {
      ctx.setFillColor(track);
      ctx.fillRect(0, h - kBar, g.availW, kBar);
      Thumb t = thumbFor(g.availW, g.cw, s.scrollX, g.maxX);
      ctx.setFillColor(thumb);
      ctx.beginPath();
      ctx.roundRect(t.pos + 1, h - kBar + 2, t.len - 2, kBar - 4, 3);
      ctx.fill();
    }
    if (g.vbar && g.hbar) // the corner where the two bars meet
    {
      ctx.setFillColor(track);
      ctx.fillRect(w - kBar, h - kBar, kBar, kBar);
    }
    drawDropOverlay(s, ctx);
  }

  // ---------------- Toolbar widgets ----------------

  View makeToolbar(float height)
  {
    View bar;
    bar.style.direction = FlexDirection::Row;
    bar.style.alignItems = Align::Center;
    bar.style.gap = 10;
    bar.style.width = Size::full();
    bar.style.height = Size::pixel(height);
    bar.style.flexShrink = 0;
    bar.style.padding = EdgeInsets{0, 12, 0, 12};
    bar.style.backgroundColor = Color{45, 45, 48};
    return bar;
  }

  View makeButton(std::function<std::string()> label, Color bg, Color hover,
                  PointerCallback onClick)
  {
    Text t;
    t.label = std::move(label);
    t.fontSize = 14;
    t.color = Color{255, 255, 255};

    View b;
    b.style.padding = EdgeInsets{6, 14, 6, 14}; // top, right, bottom, left
    b.style.backgroundColor = bg;
    b.style.hoverColor = hover;
    b.style.borderRadius = 4.0f;
    b.style.flexShrink = 0; // never squeeze a button below its label
    b.style.cursor = Cursor::Pointer;
    b.onClick = std::move(onClick);
    b.addChild(t);
    return b;
  }

  View colorSwatch(Color color, PaintState &state)
  {
    View v;
    v.style.width = Size::pixel(26);
    v.style.height = Size::pixel(26);
    v.style.flexShrink = 0;
    v.style.backgroundColor = color;
    v.style.borderRadius = 6.0f;
    // Selection is read live from state by the style callbacks.
    v.style.borderWidth = [&state, color]
    {
      return state.currentColor == color ? 3.0f : 1.0f;
    };
    v.style.borderColor = [&state, color]
    {
      return state.currentColor == color ? Color{70, 150, 240, 255}
                                         : Color{110, 110, 115, 255};
    };
    v.style.cursor = Cursor::Pointer;
    v.onClick = [&state, color]
    { state.currentColor = color; };
    return v;
  }

  View sizeButton(float diameter, float width, PaintState &state)
  {
    View outer;
    outer.style.width = Size::pixel(32);
    outer.style.height = Size::pixel(32);
    outer.style.flexShrink = 0;
    outer.style.justifyContent = Justify::Center;
    outer.style.alignItems = Align::Center;
    outer.style.borderRadius = 16.0f;
    outer.style.borderWidth = [&state, width]
    {
      return state.currentWidth == width ? 2.0f : 1.0f;
    };
    outer.style.borderColor = [&state, width]
    {
      return state.currentWidth == width ? Color{70, 150, 240, 255}
                                         : Color{90, 90, 95, 255};
    };
    outer.style.backgroundColor = Color{70, 70, 75, 255};
    outer.style.hoverColor = Color{90, 90, 96, 255};
    outer.style.cursor = Cursor::Pointer;

    View dot;
    dot.style.width = Size::pixel(diameter);
    dot.style.height = Size::pixel(diameter);
    dot.style.borderRadius = diameter / 2.0f;
    dot.style.backgroundColor = Color{235, 235, 235, 255};
    outer.addChild(std::move(dot));

    outer.onClick = [&state, width]
    { state.currentWidth = width; };
    return outer;
  }

  // One line describing the document, for the second toolbar.
  std::string infoLine(const PaintState &s)
  {
    return s.title + "  -  " + std::to_string(static_cast<int>(kDocW)) + " x " +
           std::to_string(static_cast<int>(kDocH)) + " px  -  " +
           std::to_string(s.strokes.size()) + " strokes  -  wheel: zoom   " +
           "middle / right drag: pan";
  }
} // namespace

int main()
{
  PaintState state;

  const Color blue{0, 110, 200}, blueHover{20, 130, 225};
  const Color grey{70, 70, 75}, greyHover{90, 90, 96};

  // ---- Toolbar 1: palette, brush sizes, zoom -----------------------------
  View toolbar = makeToolbar(48);
  toolbar.style.gap = 6;

  static const Color kPalette[] = {
      {20, 20, 20, 255},   {255, 255, 255, 255}, {220, 50, 50, 255},
      {245, 166, 35, 255}, {245, 220, 60, 255},  {80, 180, 90, 255},
      {50, 110, 220, 255}, {150, 80, 200, 255},  {230, 120, 170, 255},
      {120, 80, 50, 255},
  };
  for (Color c : kPalette)
    toolbar.addChild(colorSwatch(c, state));

  View spacer1;
  spacer1.style.width = Size::pixel(10);
  spacer1.style.flexShrink = 0;
  toolbar.addChild(std::move(spacer1));

  toolbar.addChild(sizeButton(6, 2, state));
  toolbar.addChild(sizeButton(12, 4, state));
  toolbar.addChild(sizeButton(20, 8, state));

  View spacer2;
  spacer2.style.flexGrow = 1;
  toolbar.addChild(std::move(spacer2));

  // The readout doubles as the notice line (open/save results).
  Text statusText;
  statusText.label = std::function<std::string()>(
      [&state]
      {
        if (!state.notice.empty() &&
            std::chrono::steady_clock::now() < state.noticeUntil)
          return state.notice;
        return std::to_string(static_cast<int>(state.zoom * 100.0f + 0.5f)) + "%";
      });
  statusText.fontSize = 14;
  statusText.color = Color{200, 200, 200};
  toolbar.addChild(statusText);

  // ---- Toolbar 2: file + zoom buttons ------------------------------------
  View toolbar2 = makeToolbar(42);
  toolbar2.addChild(makeButton([]
                               { return std::string("Open..."); },
                               blue, blueHover, [&state]
                               {
    auto path = openFilePicker("Open Painting", {{"LiteUI Paint", "*.litepaint"}});
    if (path) // empty if the user cancelled
      openPath(state, *path); }));
  toolbar2.addChild(makeButton([]
                               { return std::string("Save..."); },
                               blue, blueHover, [&state]
                               {
    auto path = saveFilePicker("Save Painting", "untitled.litepaint",
                               {{"LiteUI Paint", "*.litepaint"}}, "litepaint");
    if (!path)
      return;
    if (saveDocument(state, *path))
    {
      state.title = baseName(*path);
      setNotice(state, "Saved " + state.title);
    }
    else
    {
      setNotice(state, "Could not save " + baseName(*path));
    } }));
  toolbar2.addChild(makeButton([]
                               { return std::string("Clear"); },
                               grey, greyHover, [&state]
                               {
    state.strokes.clear();
    state.drawing = false;
    markDirty(state); }));
  toolbar2.addChild(makeButton([]
                               { return std::string("Zoom -"); },
                               grey, greyHover, [&state]
                               { zoomAboutCenter(state, state.zoom / kButtonStep); }));
  toolbar2.addChild(makeButton([]
                               { return std::string("Zoom +"); },
                               grey, greyHover, [&state]
                               { zoomAboutCenter(state, state.zoom * kButtonStep); }));
  toolbar2.addChild(makeButton([]
                               { return std::string("100%"); },
                               grey, greyHover, [&state]
                               { zoomAboutCenter(state, 1.0f); }));
  toolbar2.addChild(makeButton([]
                               { return std::string("Fit"); },
                               grey, greyHover, [&state]
                               { state.needFit = true; fitToView(state); }));

  // ---- Info row ------------------------------------------------------------
  View infoBar = makeToolbar(28);
  Text infoText;
  infoText.label = std::function<std::string()>([&state]
                                                { return infoLine(state); });
  infoText.fontSize = 13;
  infoText.color = Color{200, 200, 200};
  infoBar.addChild(infoText);

  // ---- The Canvas: fills everything under the toolbars --------------------
  View canvas;
  canvas.isCanvas = true;
  canvas.style.width = Size::full();
  canvas.style.flexGrow = 1;
  canvas.style.cursor = [&state]
  {
    return state.drag == PaintState::Drag::Pan ? Cursor::Grabbing : Cursor::Crosshair;
  };
  canvas.onPaint = [&state](CanvasContext &ctx)
  { paintPaint(state, ctx); };
  // Polled once per frame; returning true re-runs onPaint.
  canvas.canvasDirtySource = [&state]
  {
    bool d = state.dirty;
    state.dirty = false;
    return d;
  };
  // Fires on every relayout (window resize included) with the final size.
  canvas.onLayout = [&state](float, float, float w, float h)
  {
    bool resized = w != state.viewW || h != state.viewH;
    state.viewW = w;
    state.viewH = h;
    if (state.needFit)
      fitToView(state);
    else if (resized)
    {
      clampScroll(state);
      markDirty(state);
    }
  };
  // Wheel: zoom about the pointer. stopPropagation() also suppresses the
  // built-in overflow scrolling, which would otherwise pan as well.
  canvas.onWheel = [&state](WheelEvent &e)
  {
    zoomWithWheel(state, e);
    e.stopPropagation();
  };
  // The press captures the pointer, so the moves and the release below keep
  // arriving here, in canvas-local coordinates, even outside the canvas.
  //   left button          -> a scrollbar, otherwise start a stroke
  //   middle / right button -> pan
  canvas.onPointerDown = [&state](PointerEvent &e)
  {
    if (state.drag != PaintState::Drag::None || state.drawing)
      return; // one interaction at a time: ignore extra fingers/buttons
    if (e.button == MouseButton::Left)
    {
      if (pressOnScrollbar(state, e.x, e.y))
      {
        e.stopPropagation();
        return;
      }
      beginStroke(state, e);
      e.stopPropagation(); // claim the press: this view becomes the capture target
    }
    else if (e.button == MouseButton::Middle || e.button == MouseButton::Right)
    {
      beginPan(state, e.x, e.y, e.button);
      markDirty(state); // redraw so the grabbing cursor state is picked up
      e.stopPropagation();
    }
  };
  canvas.onPointerMove = [&state](PointerEvent &e)
  {
    // Moves also arrive for plain hover (buttons == 0).
    if (state.drag != PaintState::Drag::None)
    {
      const MouseButton held = state.drag == PaintState::Drag::Pan
                                   ? state.panButton
                                   : MouseButton::Left;
      if (!e.held(held)) // missed a release
      {
        state.drag = PaintState::Drag::None;
        return;
      }
      dragTo(state, e.x, e.y);
      return;
    }
    if (!state.drawing || e.pointerId != state.activePointer)
      return;
    if (!e.held(MouseButton::Left)) // missed a release: close the stroke
    {
      endStroke(state);
      return;
    }
    // Handlers run once per frame, but the pointer may have reported several
    // positions since the last one. Consume them all so fast strokes stay
    // smooth instead of turning into long straight segments.
    if (e.coalesced.empty())
    {
      extendStroke(state, e.x, e.y);
    }
    else
    {
      for (const PointerSample &smp : e.coalesced)
      {
        PointerSample local = e.toLocal(smp); // window -> this view's coords
        extendStroke(state, local.x, local.y);
      }
    }
  };
  canvas.onPointerUp = [&state](PointerEvent &e)
  {
    if (state.drag == PaintState::Drag::Pan)
    {
      if (e.button == state.panButton)
      {
        state.drag = PaintState::Drag::None;
        markDirty(state);
      }
      return;
    }
    if (state.drag != PaintState::Drag::None)
    {
      if (e.button == MouseButton::Left)
        state.drag = PaintState::Drag::None;
      return;
    }
    if (state.drawing && e.pointerId == state.activePointer &&
        e.button == MouseButton::Left)
      endStroke(state);
  };
  // Focus loss / the OS grabbing the mouse: the release will never arrive.
  // Keep what was drawn so far, just stop extending it.
  canvas.onPointerCancel = [&state](PointerEvent &e)
  {
    state.drag = PaintState::Drag::None;
    if (state.drawing && e.pointerId == state.activePointer)
      endStroke(state);
  };
  // File drop onto the canvas: highlight while a file is over it, open on drop.
  canvas.onDragEnter = [&state](DropEvent &e)
  { dragHover(state, e.hasFiles); };
  canvas.onDragLeave = [&state](DropEvent &)
  { dragHover(state, false); };
  canvas.onDrop = [&state](DropEvent &e)
  { openDropped(state, e); };

  // ---- Window -------------------------------------------------------------
  View root;
  root.style.direction = FlexDirection::Column;
  root.style.width = Size::full();
  root.style.height = Size::full();
  root.addChild(std::move(toolbar));
  root.addChild(std::move(toolbar2));
  root.addChild(std::move(infoBar));
  root.addChild(std::move(canvas));

  LiteUI ui("Paint", 1000, 700);
  ui.setRoot(root);
  // Anywhere else in the window (toolbars): same result, no highlight.
  ui.setFileDropHandler([&state](DropEvent &e)
                        { openDropped(state, e); });

  // Keyboard: app-global shortcuts (no focusable view is needed).
  {
    KeyModifiers ctrl;
    ctrl.ctrl = true;
    ui.addShortcut(ctrl, Key::Equal, [&state]
                   { zoomAboutCenter(state, state.zoom * kButtonStep); });
    ui.addShortcut(ctrl, Key::Minus, [&state]
                   { zoomAboutCenter(state, state.zoom / kButtonStep); });
    ui.addShortcut(ctrl, Key::N1, [&state]
                   { zoomAboutCenter(state, 1.0f); });
    ui.addShortcut(ctrl, Key::N0, [&state]
                   { state.needFit = true; fitToView(state); });
  }
  ui.run(); // blocks until the window closes
  return 0;
}