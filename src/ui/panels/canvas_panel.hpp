#pragma once
#include <cstdint>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "core/tools/tool.hpp"
#include "ui/panels/canvas_paint.hpp"

// The canvas: fills everything under the toolbars, right of the tool strip. It owns only interaction
// state (which pointer is in a tool gesture, which button pans, drop
// highlight); the picture and the view live in AppState. Pinned in memory,
// because the callbacks capture `this`.
//
// The canvas knows about the view (pan, scrollbars, wheel, drop) and nothing
// about drawing: pointer events for the picture go to the active tool.
//
//   left button           scrollbar, otherwise the active tool
//                         (pans instead with the Hand tool, or while Space is held)
//   middle / right button pan
//   wheel                 zoom about the pointer
class CanvasPanel
{
public:
    explicit CanvasPanel(AppState& state) : state_(state)
    {
        canvas_.isCanvas = true;
        // Sits in a row next to the tool strip: it takes the width that is
        // left, and stretches to the row's height.
        canvas_.style.width = Size::fit();
        canvas_.style.height = Size::fit();
        canvas_.style.flexGrow = 1;
        canvas_.style.cursor = [this]
        {
            if (state_.viewport.drag() == ViewDrag::Pan)
                return Cursor::Grabbing;
            return panWithLeft() ? Cursor::Grab : Cursor::Crosshair;
        };

        // Space held pans with the left button. Key-up events only reach the
        // focused view, so this works while the canvas has focus (a click on it
        // gives it focus); the Hand tool and the middle/right buttons do not
        // depend on focus.
        canvas_.focusable = true;
        canvas_.onKeyDown = [this](KeyEvent e)
        {
            if (e.key == Key::Space)
                spaceHeld_ = true;
        };
        canvas_.onKeyUp = [this](KeyEvent e)
        {
            if (e.key == Key::Space)
                spaceHeld_ = false;
        };
        canvas_.onBlur = [this] { spaceHeld_ = false; }; // a key-up can no longer arrive

        canvas_.onPaint = [this](CanvasContext& ctx)
        {
            // The display scale is only known here, not in onLayout.
            state_.viewport.setDpr(ctx.devicePixelRatio());
            lastViewportRev_ = state_.viewport.revision();
            const Stroke* preview = gesture_ ? gestureTool().preview() : nullptr;
            paintCanvas(ctx, state_.viewport, state_.drawing, preview, dropHover_);
        };
        // Polled once per frame; returning true re-runs onPaint. The picture,
        // the view and the tools' previews each carry a revision, so nothing
        // sets a dirty flag.
        canvas_.canvasDirtySource = [this]
        {
            const bool d = localDirty_ || state_.drawing.revision() != lastDrawingRev_ ||
                           state_.viewport.revision() != lastViewportRev_ ||
                           state_.tools.previewRevision() != lastPreviewRev_;
            localDirty_ = false;
            lastDrawingRev_ = state_.drawing.revision();
            lastPreviewRev_ = state_.tools.previewRevision();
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
            if (state_.viewport.drag() != ViewDrag::None || gesture_)
                return; // one interaction at a time: ignore extra fingers/buttons
            if (e.button == MouseButton::Left)
            {
                if (!state_.viewport.pressScrollbar(e.x, e.y))
                {
                    if (panWithLeft())
                    {
                        state_.viewport.beginPan(e.x, e.y);
                        panButton_ = MouseButton::Left;
                    }
                    else
                    {
                        beginGesture(e);
                    }
                }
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
        canvas_.onPointerLeave = [this](PointerEvent&) { state_.clearHover(); };
        canvas_.onPointerUp = [this](PointerEvent& e) { onUp(e); };
        // The OS took the pointer (alt-tab, system dialog, ...): keep what was
        // drawn so far, just stop extending it.
        canvas_.onPointerCancel = [this](PointerEvent& e)
        {
            state_.viewport.endDrag();
            if (gesture_ && e.pointerId == activePointer_)
                cancelGesture();
        };

        // File drop onto the canvas: highlight while a file is over it, open on drop.
        canvas_.onDragEnter = [this](DropEvent& e) { setDropHover(e.hasFiles); };
        canvas_.onDragLeave = [this](DropEvent&) { setDropHover(false); };
        canvas_.onDrop = [this](DropEvent& e)
        {
            setDropHover(false);
            openDroppedGuarded(state_, e.paths);
        };
    }
    CanvasPanel(const CanvasPanel&) = delete;
    CanvasPanel& operator=(const CanvasPanel&) = delete;

    View& view() { return canvas_; }

private:
    // A left-button drag moves the view: the Hand tool, or Space held.
    bool panWithLeft() { return spaceHeld_ || state_.currentTool().pansView(); }

    static PointerButton toButton(MouseButton b)
    {
        switch (b)
        {
        case MouseButton::Left:
            return PointerButton::Left;
        case MouseButton::Middle:
            return PointerButton::Middle;
        case MouseButton::Right:
            return PointerButton::Right;
        case MouseButton::None:
            break;
        }
        return PointerButton::None;
    }

    static PointerInfo toInfo(const PointerEvent& e)
    {
        PointerInfo info;
        info.button = toButton(e.button);
        info.pressure = e.pressure;
        info.mods = PointerMods{e.mods.shift, e.mods.ctrl, e.mods.alt};
        info.pointerId = e.pointerId;
        return info;
    }

    // Built per event: pxScale changes with zoom.
    ToolContext context()
    {
        return ToolContext{state_.drawing, state_.brush, state_.viewport.pxScale()};
    }

    // The whole gesture goes to the tool that got the press, even if the
    // selected tool changes in the middle (a shortcut, say).
    Tool& gestureTool() { return state_.tools.get(gestureTool_); }

    void beginGesture(const PointerEvent& e)
    {
        gesture_ = true;
        activePointer_ = e.pointerId;
        gestureTool_ = state_.activeTool;
        if (gestureTool().usesColor())
            state_.recentColors.use(state_.brush.color);
        ToolContext ctx = context();
        gestureTool().pointerDown(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
    }

    void endGesture(const PointerEvent& e)
    {
        ToolContext ctx = context();
        gestureTool().pointerUp(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
        gesture_ = false;
        activePointer_ = 0;
    }

    void cancelGesture()
    {
        ToolContext ctx = context();
        gestureTool().cancel(ctx);
        gesture_ = false;
        activePointer_ = 0;
    }

    void onMove(PointerEvent& e)
    {
        // Moves also arrive for plain hover (buttons == 0). The position goes to
        // the status bar; it is not part of any revision, so it repaints nothing.
        state_.setHover(e.x, e.y);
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
        if (!gesture_ || e.pointerId != activePointer_)
            return;
        if (!e.held(MouseButton::Left)) // missed a release: end the gesture
        {
            endGesture(e);
            return;
        }
        // Handlers run once per frame, but the pointer may have reported
        // several positions since the last one. Consume them all so fast
        // strokes stay smooth instead of turning into long straight segments.
        ToolContext ctx = context();
        Tool& tool = gestureTool();
        const PointerInfo info = toInfo(e);
        if (e.coalesced.empty())
        {
            tool.pointerMove(ctx, state_.viewport.toDoc(e.x, e.y), info);
        }
        else
        {
            for (const PointerSample& smp : e.coalesced)
            {
                const PointerSample local = e.toLocal(smp); // window -> this view's coords
                tool.pointerMove(ctx, state_.viewport.toDoc(local.x, local.y), info);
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
        if (gesture_ && e.pointerId == activePointer_ && e.button == MouseButton::Left)
            endGesture(e);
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

    bool spaceHeld_ = false;
    bool gesture_ = false; // a tool gesture is in progress, started by activePointer_
    ToolId gestureTool_ = ToolId::Pen;
    uint32_t activePointer_ = 0;
    MouseButton panButton_ = MouseButton::None;
    bool dropHover_ = false;

    bool localDirty_ = true;
    unsigned lastDrawingRev_ = ~0u;
    unsigned lastViewportRev_ = ~0u;
    unsigned lastPreviewRev_ = ~0u;
};
