#pragma once

// The arithmetic behind the scrollbars and the page's place in the view, with no
// state: give it sizes, get sizes back. The Viewport (viewport.hpp) keeps the
// zoom and the scroll and asks for these. Pure, no liteui, unit-tested alone.

// The page is shown inside a margin, and a scrollbar is this thick.
inline constexpr float kViewMargin = 24.0f;
inline constexpr float kScrollbarSize = 12.0f; // keep equal to liteui's kScrollbarThickness
inline constexpr float kMinThumbLen = 24.0f;

// Sizes derived from the viewport: where the page sits and how far it scrolls.
struct ViewGeometry
{
    float cw = 0, ch = 0; // zoomed content size (page + margins)
    bool vbar = false, hbar = false;
    float availW = 0, availH = 0; // view minus the scrollbars showing
    float offX = 0, offY = 0;     // centering offset on an axis that fits
    float maxX = 0, maxY = 0;     // largest scroll offset
};

struct Thumb
{
    float pos = 0, len = 0;
};

// The geometry of a docW x docH page shown at `pxScale` logical units per
// document unit in a view of viewW x viewH logical units. Whether a scrollbar
// shows is worked out here, and a bar takes space from the other axis.
ViewGeometry computeViewGeometry(float docW, float docH, float pxScale, float viewW, float viewH);

// A scrollbar thumb on a track of length `track`, for content of length
// `content` scrolled by `scroll` (0..maxScroll). Never shorter than kMinThumbLen
// (nor longer than the track); on a track shorter than kMinThumbLen the thumb
// fills the track.
Thumb scrollbarThumb(float track, float content, float scroll, float maxScroll);