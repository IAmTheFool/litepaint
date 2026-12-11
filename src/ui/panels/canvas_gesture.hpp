#pragma once
#include <cstdint>
#include "liteui.hpp"
#include "core/document/stroke.hpp"
#include "core/tools/tool.hpp"
#include "state/app_state.hpp"

// The part of the canvas that hands pointer events to the active tool. It owns
// which pointer is in a gesture and which tool got the press; it knows nothing
// about panning, scrollbars or drops (canvas_view_input.hpp, canvas_drop.hpp).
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

    // The live preview of the shape being dragged, or null.
    const Stroke* preview() { return active_ ? tool().preview() : nullptr; }

    void begin(const PointerEvent& e)
    {
        active_ = true;
        activePointer_ = e.pointerId;
        tool_ = state_.activeTool;
        if (tool().usesColor())
            state_.recentColors.use(state_.brush.color);
        ToolContext ctx = context();
        tool().pointerDown(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
    }

    // A move of the owning pointer. A move with the left button no longer held
    // means a release was missed: the gesture ends there.
    void move(const PointerEvent& e)
    {
        if (!owns(e.pointerId))
            return;
        if (!e.held(MouseButton::Left)) // missed a release: end the gesture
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
    }

    // The left button went up over the owning pointer.
    void release(const PointerEvent& e)
    {
        if (owns(e.pointerId) && e.button == MouseButton::Left)
            end(e);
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

    // Built per event: pxScale changes with zoom.
    ToolContext context() { return ToolContext{state_.drawing, state_.brush, state_.viewport.pxScale()}; }

    Tool& tool() { return state_.tools.get(tool_); }

    void end(const PointerEvent& e)
    {
        ToolContext ctx = context();
        tool().pointerUp(ctx, state_.viewport.toDoc(e.x, e.y), toInfo(e));
        finish();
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
    ToolId tool_ = ToolId::Pen;
    uint32_t activePointer_ = 0;
};
