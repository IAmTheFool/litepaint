#pragma once
#include "liteui.hpp"
#include "core/viewport/wheel_mapping.hpp"
#include "state/app_state.hpp"

// The part of the canvas that moves the view: panning (Hand tool, Space, middle
// button), scrollbars and the wheel. It owns which button is panning and whether
// Space is held; the zoom and scroll themselves are in AppState::viewport. It
// knows nothing about tools (canvas_gesture.hpp) except whether the active one
// pans and which cursor it wants.
//
//   left button           scrollbar, the thumbnail (when it shows), otherwise the active tool
//                         (pans instead with the Hand tool, or while Space is held)
//   right button          the active tool, with Color 2 (pans with the Hand tool)
//   middle button         pan
//   wheel                 scrolls; Shift+wheel sideways; Ctrl+wheel zooms about the
//                         pointer (the "wheel zooms" setting swaps the first and
//                         the last; the rule is core/viewport/wheel_mapping.hpp)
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
        if (panWithLeft())
            return Cursor::Grab;
        switch (state_.currentTool().cursor())
        {
        case ToolCursor::Grab:
            return Cursor::Grab;
        case ToolCursor::Arrow:
            return Cursor::Default;
        case ToolCursor::Text:
            return Cursor::Text;
        case ToolCursor::Move:
            return Cursor::Move;
        case ToolCursor::Crosshair:
            break;
        }
        return Cursor::Crosshair;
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
    // would otherwise move the view a second time.
    void wheel(WheelEvent& e)
    {
        switch (wheelAction(e.mods.ctrl, e.mods.shift, state_.wheelZooms))
        {
        case WheelAction::Zoom:
            state_.viewport.zoomWithWheel(e.dy, e.precise, e.x, e.y);
            break;
        case WheelAction::ScrollY:
            state_.viewport.scrollBy(e.dx, e.dy);
            break;
        case WheelAction::ScrollX:
            // Some systems already turn Shift+wheel into a sideways delta.
            state_.viewport.scrollBy(e.dx != 0.0f ? e.dx : e.dy, 0.0f);
            break;
        }
        e.stopPropagation();
    }

    // A press of the left, middle or right button. True when the view took it (a
    // scrollbar; a pan with the middle button, or with the left or right button
    // under the Hand tool or Space); false when it belongs to the active tool.
    bool press(const PointerEvent& e)
    {
        if (e.button == MouseButton::Left && state_.viewport.pressScrollbar(e.x, e.y))
            return true;
        // The thumbnail (View tab) sits over the picture, so it gets the press before a tool or a pan does.
        if (e.button == MouseButton::Left && state_.viewOptions.thumbnail() && state_.viewport.pressNavigator(e.x, e.y))
            return true;
        const bool toolButton = e.button == MouseButton::Left || e.button == MouseButton::Right;
        if (e.button != MouseButton::Middle && !(toolButton && panWithLeft()))
            return false;
        state_.viewport.beginPan(e.x, e.y);
        panButton_ = e.button;
        return true;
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
