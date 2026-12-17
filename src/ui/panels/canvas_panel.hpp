#pragma once
#include "state/selection_commands.hpp"
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "ui/panels/canvas_damage.hpp"
#include "ui/panels/canvas_drop.hpp"
#include "ui/panels/canvas_gesture.hpp"
#include "ui/panels/canvas_paint.hpp"
#include "ui/panels/page_texture.hpp"
#include "ui/panels/canvas_view_input.hpp"
#include "ui/text_input.hpp"

// The canvas: fills everything under the toolbars, right of the tool strip. It is
// the wiring between liteui's events and three small parts, each with one job:
//
//   CanvasViewInput   panning, scrollbars, the wheel, Space (canvas_view_input.hpp)
//   CanvasGesture     pointer events for the picture, to the active tool (canvas_gesture.hpp)
//   CanvasDrop        a file dropped on the canvas (canvas_drop.hpp)
//
// plus the damage tracker that says what to repaint. The picture and the view
// live in AppState; this class owns only those parts. Pinned in memory, because
// the callbacks capture `this`.
//
// The press decides who gets the gesture: the view (scrollbar, the middle button,
// or a pan with the Hand tool or Space) or the tool. One interaction at a time.
class CanvasPanel
{
public:
    CanvasPanel(AppState& state, DamagePoller& damage)
        : state_(state), viewInput_(state), gesture_(state), tracker_(state, texture_), drop_(state, tracker_)
    {
        canvas_.isCanvas = true;
        // Sits in a row next to the tool strip: it takes the width that is
        // left, and stretches to the row's height.
        canvas_.style.width = Size::fit();
        canvas_.style.height = Size::fit();
        canvas_.style.flexGrow = 1;
        canvas_.style.cursor = [this] { return cursor(); };

        canvas_.focusable = true;
        canvas_.onKeyDown = [this](KeyEvent e)
        {
            if (routeTextKey(state_, e.key, e.mods))
                return; // typing: Space is a space, not a pan
            if (e.key == Key::Escape && state_.canvasResize.active())
                return state_.canvasResize.end();
            viewInput_.keyDown(e);
            gesture_.key(e);
        };
        canvas_.onKeyUp = [this](KeyEvent e) { viewInput_.keyUp(e); };
        canvas_.onTextInput = [this](uint32_t cp) { typeCodepoint(state_, cp); };
        canvas_.onTextPreedit = [this](const std::string& s, int cursorBegin, int) { state_.textPreedit(s, cursorBegin); };
        canvas_.textInputArea = [this] { return textInputArea(); };
        canvas_.onFocus = [this] { focused_ = true; };
        canvas_.onBlur = [this]
        {
            focused_ = false;
            viewInput_.blur();
        };
        // Pressing a ribbon button takes the focus away; an open text box takes
        // it back, so that typing carries on.
        canvas_.wantsFocus = [this] { return !focused_ && state_.editingText() && !state_.overlays().any(); };

        canvas_.onPaint = [this](CanvasContext& ctx)
        {
            // The display scale is only known here, not in onLayout.
            state_.viewport.setDpr(ctx.devicePixelRatio());
            tracker_.painted();
            paintCanvas(ctx, state_.viewport, state_.artwork, texture_, tracker_.currentOverlay(), drop_.hovering(),
                        state_.viewOptions);
        };
        // Retained: the canvas keeps its pixels, and a repaint only redraws the
        // box that changed (a stroke, a shape being dragged) unless the whole view
        // did (zoom, pan, resize, undo, ...). The tracker compares revisions
        // once per frame and reports what it finds; nothing sets a dirty flag.
        canvas_.canvasRetained = true;
        damage_ = damage.track([this](CanvasDamage& d) { tracker_.report(d); });
        canvas_.canvasDamage = damage_;
        // Fires on every relayout (window resize included) with the final size.
        canvas_.onLayout = [this](float, float, float w, float h)
        { state_.viewport.setViewSize(w, h); };

        canvas_.onWheel = [this](WheelEvent& e) { viewInput_.wheel(e); };

        // The press captures the pointer, so the moves and the release keep
        // arriving here in canvas-local coordinates, even outside the canvas.
        canvas_.onPointerDown = [this](PointerEvent& e) { onDown(e); };
        canvas_.onPointerMove = [this](PointerEvent& e) { onMove(e); };
        // Right click with a selection tool: its commands.
        canvas_.onContextMenu = [this](PointerEvent& e) {
            const float right = e.windowX - e.x + state_.viewport.viewW();
            const float bottom = e.windowY - e.y + state_.viewport.viewH();
            openSelectionMenu(state_, e.windowX, e.windowY, right, bottom);
        };
        canvas_.onPointerLeave = [this](PointerEvent&) { state_.clearHover(); };
        canvas_.onPointerUp = [this](PointerEvent& e) { onUp(e); };
        canvas_.onDoubleClick = [this](PointerEvent& e) { gesture_.doubleClick(e); };
        // The OS took the pointer (alt-tab, system dialog, ...): keep what was
        // drawn so far, just stop extending it.
        canvas_.onPointerCancel = [this](PointerEvent& e)
        {
            state_.canvasResize.end();
            viewInput_.cancel();
            gesture_.cancel(e);
        };

        canvas_.onDragEnter = [this](DropEvent& e) { drop_.enter(e.hasFiles); };
        canvas_.onDragLeave = [this](DropEvent&) { drop_.leave(); };
        canvas_.onDrop = [this](DropEvent& e) { drop_.drop(e.paths); };
    }
    CanvasPanel(const CanvasPanel&) = delete;
    CanvasPanel& operator=(const CanvasPanel&) = delete;

    View& view() { return canvas_; }

private:
    // The handles' resize arrows, else what the view or the tool wants.
    Cursor cursor() const
    {
        if (state_.viewOptions.thumbnail() && (state_.viewport.drag() == ViewDrag::Navigator || overThumbnail()))
            return Cursor::Pointer;
        using Grip = CanvasResize::Grip;
        Grip g = state_.canvasResize.grip;
        if (g == Grip::None && state_.hoverValid() && !viewInput_.dragging() && !viewInput_.panWithLeft() &&
            !gesture_.active() && !hasSelection(state_))
            g = CanvasResize::hit(state_.viewport.toDoc(state_.hoverX(), state_.hoverY()), state_.artwork.width(),
                                  state_.artwork.height(), state_.viewport.pxScale());
        switch (g)
        {
        case Grip::Right: return Cursor::ResizeEW;
        case Grip::Bottom: return Cursor::ResizeNS;
        case Grip::Corner: return Cursor::ResizeNWSE;
        case Grip::None: break;
        }
        return viewInput_.cursor();
    }

    // The pointer is over the thumbnail panel and nothing else holds it.
    bool overThumbnail() const
    {
        return state_.hoverValid() && !viewInput_.dragging() && !gesture_.active() &&
               state_.viewport.navigator().contains(state_.hoverX(), state_.hoverY());
    }

    void onDown(PointerEvent& e)
    {
        if (state_.canvasResize.active())
        {
            if (e.button == MouseButton::Right) // right click cancels the drag
                state_.canvasResize.end();
            return e.stopPropagation();
        }
        if (viewInput_.dragging() || gesture_.active())
            return; // one interaction at a time: ignore extra fingers/buttons
        // Left and right draw (Color 1 and Color 2); the middle button pans.
        if (e.button == MouseButton::Left || e.button == MouseButton::Middle || e.button == MouseButton::Right)
        {
            if (!viewInput_.press(e) &&
                !(e.button == MouseButton::Left && beginCanvasResize(state_, state_.viewport.toDoc(e.x, e.y))))
                gesture_.begin(e);
            e.stopPropagation(); // claim the press: this view becomes the capture target
        }
    }

    void onMove(PointerEvent& e)
    {
        // Moves also arrive for plain hover (buttons == 0). The position goes to
        // the status bar; it is not part of any revision, so it repaints nothing.
        state_.setHover(e.x, e.y);
        if (state_.canvasResize.active())
        {
            if (!e.held(MouseButton::Left)) // missed a release
                return commitCanvasResize(state_);
            return state_.canvasResize.drag(state_.viewport.toDoc(e.x, e.y));
        }
        if (!viewInput_.move(e))
            gesture_.move(e);
    }

    void onUp(PointerEvent& e)
    {
        if (state_.canvasResize.active())
        {
            if (e.button == MouseButton::Left)
                commitCanvasResize(state_);
            return;
        }
        if (!viewInput_.release(e))
            gesture_.release(e);
    }

    // Where the input method should put its window; nothing unless typing.
    std::optional<TextInputArea> textInputArea()
    {
        if (!state_.editingText() || state_.overlays().any())
            return std::nullopt;
        const auto caret = state_.currentTool().textCaret();
        if (!caret)
            return std::nullopt;
        const Point top = state_.viewport.toLocal(caret->first), bottom = state_.viewport.toLocal(caret->second);
        return TextInputArea{top.x, top.y, 1.0f, bottom.y - top.y};
    }

    AppState& state_;
    View canvas_;
    bool focused_ = false; // the canvas has the keyboard

    CanvasViewInput viewInput_;
    CanvasGesture gesture_;
    PageTexture texture_; // the picture on the GPU; the tracker keeps it in step
    CanvasDamageTracker tracker_;
    CanvasDrop drop_; // after tracker_: it invalidates through it
    std::shared_ptr<CanvasDamage> damage_; // what a worker thread would invalidate, too
};
