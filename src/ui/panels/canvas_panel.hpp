#pragma once
#include <cstdint>
#include "liteui.hpp"
#include "app/app_state.hpp"
#include "ui/panels/canvas_paint.hpp"

// The canvas: fills everything under the toolbars. It owns only interaction
// state (which pointer is drawing, which button pans, drop highlight); the
// picture and the view live in AppState. Pinned in memory, because the
// callbacks capture `this`.
//
//   left button           scrollbar, otherwise draw a stroke
//   middle / right button pan
//   wheel                 zoom about the pointer
class CanvasPanel
{
public:
    explicit CanvasPanel(AppState& state) : state_(state)
    {
        canvas_.isCanvas = true;
        canvas_.style.width = Size::full();
        canvas_.style.flexGrow = 1;
        canvas_.style.cursor = [this]
        {
            return state_.viewport.drag() == ViewDrag::Pan ? Cursor::Grabbing : Cursor::Crosshair;
        };

        canvas_.onPaint = [this](CanvasContext& ctx)
        {
            // The display scale is only known here, not in onLayout.
            state_.viewport.setDpr(ctx.devicePixelRatio());
            lastViewportRev_ = state_.viewport.revision();
            paintCanvas(ctx, state_.viewport, state_.drawing, dropHover_);
        };
        // Polled once per frame; returning true re-runs onPaint. The picture
        // and the view each carry a revision, so nothing sets a dirty flag.
        canvas_.canvasDirtySource = [this]
        {
            const bool d = localDirty_ || state_.drawing.revision() != lastDrawingRev_ ||
                           state_.viewport.revision() != lastViewportRev_;
            localDirty_ = false;
            lastDrawingRev_ = state_.drawing.revision();
            lastViewportRev_ = state_.viewport.revision();
            return d;
        };
        // Fires on every relayout (window resize included) with the final size.
        canvas_.onLayout = [this](float, float, float w, float h)
        { state_.viewport.setViewSize(w, h); };

        // stopPropagation() also suppresses the built-in overflow scrolling,
        // which would otherwise pan as well.
        canvas_.onWheel = [this](WheelEvent& e)
        {
            state_.viewport.zoomWithWheel(e.dy, e.precise, e.x, e.y);
            e.stopPropagation();
        };

        // The press captures the pointer, so the moves and the release keep
        // arriving here in canvas-local coordinates, even outside the canvas.
        canvas_.onPointerDown = [this](PointerEvent& e)
        {
            if (state_.viewport.drag() != ViewDrag::None || drawing_)
                return; // one interaction at a time: ignore extra fingers/buttons
            if (e.button == MouseButton::Left)
            {
                if (!state_.viewport.pressScrollbar(e.x, e.y))
                    beginStroke(e);
                e.stopPropagation(); // claim the press: this view becomes the capture target
            }
            else if (e.button == MouseButton::Middle || e.button == MouseButton::Right)
            {
                state_.viewport.beginPan(e.x, e.y);
                panButton_ = e.button;
                e.stopPropagation();
            }
        };
        canvas_.onPointerMove = [this](PointerEvent& e) { onMove(e); };
        canvas_.onPointerUp = [this](PointerEvent& e) { onUp(e); };
        // The OS took the pointer (alt-tab, system dialog, ...): keep what was
        // drawn so far, just stop extending it.
        canvas_.onPointerCancel = [this](PointerEvent& e)
        {
            state_.viewport.endDrag();
            if (drawing_ && e.pointerId == activePointer_)
                endStroke();
        };

        // File drop onto the canvas: highlight while a file is over it, open on drop.
        canvas_.onDragEnter = [this](DropEvent& e) { setDropHover(e.hasFiles); };
        canvas_.onDragLeave = [this](DropEvent&) { setDropHover(false); };
        canvas_.onDrop = [this](DropEvent& e)
        {
            setDropHover(false);
            state_.openDropped(e.paths);
        };
    }
    CanvasPanel(const CanvasPanel&) = delete;
    CanvasPanel& operator=(const CanvasPanel&) = delete;

    View& view() { return canvas_; }

private:
    void beginStroke(const PointerEvent& e)
    {
        drawing_ = true;
        activePointer_ = e.pointerId;
        state_.drawing.beginStroke(state_.viewport.toDoc(e.x, e.y), state_.brush.color,
                                   state_.brush.width);
    }

    // Skips points closer than ~1.5 screen pixels to the previous one.
    void extendStroke(float x, float y)
    {
        const float minDist = 1.5f / state_.viewport.pxScale();
        state_.drawing.extendStroke(state_.viewport.toDoc(x, y), minDist);
    }

    void endStroke()
    {
        drawing_ = false;
        activePointer_ = 0;
        state_.drawing.endStroke();
    }

    void onMove(PointerEvent& e)
    {
        // Moves also arrive for plain hover (buttons == 0).
        Viewport& vp = state_.viewport;
        if (vp.drag() != ViewDrag::None)
        {
            const MouseButton held = vp.drag() == ViewDrag::Pan ? panButton_ : MouseButton::Left;
            if (!e.held(held)) // missed a release
            {
                vp.endDrag();
                return;
            }
            vp.dragTo(e.x, e.y);
            return;
        }
        if (!drawing_ || e.pointerId != activePointer_)
            return;
        if (!e.held(MouseButton::Left)) // missed a release: close the stroke
        {
            endStroke();
            return;
        }
        // Handlers run once per frame, but the pointer may have reported
        // several positions since the last one. Consume them all so fast
        // strokes stay smooth instead of turning into long straight segments.
        if (e.coalesced.empty())
        {
            extendStroke(e.x, e.y);
        }
        else
        {
            for (const PointerSample& smp : e.coalesced)
            {
                const PointerSample local = e.toLocal(smp); // window -> this view's coords
                extendStroke(local.x, local.y);
            }
        }
    }

    void onUp(PointerEvent& e)
    {
        Viewport& vp = state_.viewport;
        if (vp.drag() == ViewDrag::Pan)
        {
            if (e.button == panButton_)
                vp.endDrag();
            return;
        }
        if (vp.drag() != ViewDrag::None)
        {
            if (e.button == MouseButton::Left)
                vp.endDrag();
            return;
        }
        if (drawing_ && e.pointerId == activePointer_ && e.button == MouseButton::Left)
            endStroke();
    }

    void setDropHover(bool on)
    {
        if (dropHover_ != on)
        {
            dropHover_ = on;
            localDirty_ = true;
        }
    }

    AppState& state_;
    View canvas_;

    bool drawing_ = false;
    uint32_t activePointer_ = 0;
    MouseButton panButton_ = MouseButton::None;
    bool dropHover_ = false;

    bool localDirty_ = true;
    unsigned lastDrawingRev_ = ~0u;
    unsigned lastViewportRev_ = ~0u;
};
