#pragma once
#include <cstdint>
#include "liteui.hpp"
#include "core/tools/tool.hpp"
#include "state/app_state.hpp"

// The part of the canvas that hands pointer events to the active tool. It owns
// which pointer is in a gesture, which button started it and which tool got the
// press; it knows nothing about panning, scrollbars or drops
// (canvas_view_input.hpp, canvas_drop.hpp).
//
// The left button draws with Color 1, the right button with Color 2: the context
// the tool gets already holds the colors of the button that started the gesture.
//
// A whole gesture (press, moves, release or cancel) goes to the tool that got the
// press, even if the selected tool changes in the middle (a shortcut, say).
// Pinned in memory like the panel that owns it: it holds a reference to AppState.
class CanvasGesture
{
public:
    explicit CanvasGesture(AppState& state) : state_(state) {}
    CanvasGesture(const CanvasGesture&) = delete;
    CanvasGesture& operator=(const CanvasGesture&) = delete;

    bool active() const { return active_; }
    // True when `pointerId` is the pointer that started the running gesture.
    bool owns(uint32_t pointerId) const { return active_ && pointerId == activePointer_; }

    void begin(const PointerEvent& e)
    {
        active_ = true;
        activePointer_ = e.pointerId;
        button_ = e.button;
        tool_ = state_.activeTool;
        ToolContext ctx = context();
        if (tool().usesColor())
            state_.recentColors.use(ctx.color);
        tool().pointerDown(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
        state_.applyToolRequests();
    }

    // A move of the owning pointer. A move with the button that started the
    // gesture no longer held means a release was missed: the gesture ends there.
    void move(const PointerEvent& e)
    {
        if (!active_)
        {
            hover(e); // no gesture: the pointer is just passing over the picture
            return;
        }
        if (!owns(e.pointerId))
            return;
        if (!e.held(button_)) // missed a release: end the gesture
        {
            end(e);
            return;
        }
        // Handlers run once per frame, but the pointer may have reported
        // several positions since the last one. Consume them all so fast
        // strokes stay smooth instead of turning into long straight segments.
        ToolContext ctx = context();
        Tool& t = tool();
        const PointerInfo info = toInfo(e);
        if (e.coalesced.empty())
        {
            t.pointerMove(ctx, state_.viewport.toDoc(e.x, e.y), info);
        }
        else
        {
            for (const PointerSample& smp : e.coalesced)
            {
                const PointerSample local = e.toLocal(smp); // window -> this view's coords
                t.pointerMove(ctx, state_.viewport.toDoc(local.x, local.y), info);
            }
        }
        state_.applyToolRequests();
    }

    // The pointer moves over the picture with no gesture running: the active tool may
    // follow it (a polygon's rubber band).
    void hover(const PointerEvent& e)
    {
        ToolContext ctx = context();
        state_.currentTool().hover(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
        state_.applyToolRequests();
    }

    // The button that started the gesture went up over the owning pointer.
    void release(const PointerEvent& e)
    {
        if (owns(e.pointerId) && e.button == button_)
            end(e);
    }

    // A second left click in quick succession. It arrives after the press and the
    // release of that click, so no gesture is running: it goes to the tool that
    // had the last gesture.
    void doubleClick(const PointerEvent& e)
    {
        if (active_ || e.button != MouseButton::Left)
            return;
        ToolContext ctx = context();
        tool().onDoubleClick(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
    }

    // A key for the active tool (Enter, Backspace, Delete; Escape comes through the
    // window's shortcut, see ui/window_bindings.hpp). True when the tool used it.
    bool key(const KeyEvent& e)
    {
        ToolKeyEvent ev;
        ev.mods = PointerMods{e.mods.shift, e.mods.ctrl, e.mods.alt};
        switch (e.key)
        {
        case Key::Enter:
            ev.key = ToolKey::Enter;
            break;
        case Key::Backspace:
            ev.key = ToolKey::Backspace;
            break;
        case Key::Delete:
            ev.key = ToolKey::Delete;
            break;
        default:
            return false;
        }
        return state_.toolKey(ev);
    }

    // The OS took the pointer: keep what was drawn so far, just stop extending it.
    void cancel(const PointerEvent& e)
    {
        if (owns(e.pointerId))
            cancel();
    }

private:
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

    // Built per event: pxScale changes with zoom. The colors are the ones of the
    // button that started the gesture.
    ToolContext context() { return state_.toolContext(toButton(button_)); }

    Tool& tool() { return state_.tools.get(tool_); }

    void end(const PointerEvent& e)
    {
        ToolContext ctx = context();
        tool().pointerUp(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
        finish();
        state_.applyToolRequests(); // after finish(): a tool may switch to another (Pick color)
    }

    void cancel()
    {
        ToolContext ctx = context();
        tool().cancel(ctx);
        finish();
    }

    void finish()
    {
        active_ = false;
        activePointer_ = 0;
    }

    AppState& state_;
    bool active_ = false; // a tool gesture is in progress, started by activePointer_
    ToolId tool_ = ToolId::Pen; // the tool of the running gesture, or of the last one
    MouseButton button_ = MouseButton::Left; // the button that started it
    uint32_t activePointer_ = 0;
};
