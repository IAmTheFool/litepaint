#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"

// The part of the canvas that moves the view: panning (Hand tool, Space, middle
// and right button), scrollbars and the wheel. It owns which button is panning
// and whether Space is held; the zoom and scroll themselves are in
// AppState::viewport. It knows nothing about tools (canvas_gesture.hpp).
//
//   left button           scrollbar, otherwise the active tool
//                         (pans instead with the Hand tool, or while Space is held)
//   middle / right button pan
//   wheel                 zoom about the pointer
class CanvasViewInput
{
public:
    explicit CanvasViewInput(AppState& state) : state_(state) {}
    CanvasViewInput(const CanvasViewInput&) = delete;
    CanvasViewInput& operator=(const CanvasViewInput&) = delete;

    // A left-button drag moves the view: the Hand tool, or Space held.
    bool panWithLeft() const { return spaceHeld_ || state_.currentTool().pansView(); }

    // A scrollbar thumb drag or a pan is running.
    bool dragging() const { return state_.viewport.drag() != ViewDrag::None; }

    Cursor cursor() const
    {
        if (state_.viewport.drag() == ViewDrag::Pan)
            return Cursor::Grabbing;
        return panWithLeft() ? Cursor::Grab : Cursor::Crosshair;
    }

    // Space held pans with the left button. Key-up events only reach the focused
    // view, so this works while the canvas has focus (a click on it gives it
    // focus); the Hand tool and the middle/right buttons do not depend on focus.
    void keyDown(const KeyEvent& e)
    {
        if (e.key == Key::Space)
            spaceHeld_ = true;
    }
    void keyUp(const KeyEvent& e)
    {
        if (e.key == Key::Space)
            spaceHeld_ = false;
    }
    void blur() { spaceHeld_ = false; } // a key-up can no longer arrive

    // stopPropagation() also suppresses the built-in overflow scrolling, which
    // would otherwise pan as well.
    void wheel(WheelEvent& e)
    {
        state_.viewport.zoomWithWheel(e.dy, e.precise, e.x, e.y);
        e.stopPropagation();
    }

    // A left press. True when the view took it (a scrollbar, or a pan with the
    // Hand tool or Space); false when it belongs to the active tool.
    bool pressLeft(const PointerEvent& e)
    {
        if (state_.viewport.pressScrollbar(e.x, e.y))
            return true;
        if (!panWithLeft())
            return false;
        state_.viewport.beginPan(e.x, e.y);
        panButton_ = MouseButton::Left;
        return true;
    }

    // A middle or right press starts a pan.
    void pressPan(const PointerEvent& e)
    {
        state_.viewport.beginPan(e.x, e.y);
        panButton_ = e.button;
    }

    // A move while a view drag runs. True when the move was the view's: the
    // drag went on, or it ended because its button is no longer held.
    bool move(const PointerEvent& e)
    {
        Viewport& vp = state_.viewport;
        if (vp.drag() == ViewDrag::None)
            return false;
        const MouseButton held = vp.drag() == ViewDrag::Pan ? panButton_ : MouseButton::Left;
        if (!e.held(held)) // missed a release
            vp.endDrag();
        else
            vp.dragTo(e.x, e.y);
        return true;
    }

    // A release while a view drag runs. True when it was the view's.
    bool release(const PointerEvent& e)
    {
        Viewport& vp = state_.viewport;
        if (vp.drag() == ViewDrag::Pan)
        {
            if (e.button == panButton_)
                vp.endDrag();
            return true;
        }
        if (vp.drag() != ViewDrag::None)
        {
            if (e.button == MouseButton::Left)
                vp.endDrag();
            return true;
        }
        return false;
    }

    void cancel() { state_.viewport.endDrag(); }

private:
    AppState& state_;
    bool spaceHeld_ = false;
    MouseButton panButton_ = MouseButton::None;
};
