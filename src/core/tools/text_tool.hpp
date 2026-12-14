#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include "core/clipboard/clipboard_port.hpp"
#include "core/geometry/irect.hpp"
#include "core/tools/box_handles.hpp"
#include "core/tools/text_box.hpp"
#include "core/tools/text_overlay.hpp"
#include "core/tools/text_session.hpp"
#include "core/tools/text_tool_keys.hpp"
#include "core/tools/tool.hpp"

// The Text tool: drag a box, type in it, click outside to keep it.
//
// While the box is open its text is already on the picture, inside one edit of
// the Artwork that is taken off and redrawn after every change (TextBoxSession,
// TextPreview). So the preview is exactly what will be kept.
class TextTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        session_.dropIfStale(ctx.art);
        if (info.button != PointerButton::Left)
            return;
        press_ = last_ = p;
        preferredX_ = -1;
        if (!session_.isOpen())
        {
            drag_ = Drag::Create;
            return;
        }
        const text_box::Zone zone = text_box::zoneAt(session_.box(), p, shape::kHandleHit / ctx.pxScale, &grab_);
        orig_ = session_.box();
        if (zone == text_box::Zone::Handle)
            drag_ = Drag::Resize;
        else if (zone == text_box::Zone::Border)
            drag_ = Drag::Move;
        else if (zone == text_box::Zone::Outside)
        {
            session_.commit(ctx);
            drag_ = Drag::Create;
        }
        else
        {
            drag_ = Drag::Select;
            session_.endComposing(ctx); // positions are those of the text without it
            if (session_.shape())
                session_.editor().moveTo(session_.hit(p), info.mods.shift);
            wake();
        }
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        session_.dropIfStale(ctx.art);
        last_ = p;
        if (!session_.isOpen())
            return;
        if (drag_ == Drag::Select && session_.shape())
        {
            session_.editor().moveTo(session_.hit(p), true);
            wake();
        }
        else if (drag_ == Drag::Move || drag_ == Drag::Resize)
        {
            shape::BoxGrab grab = grab_;
            if (drag_ == Drag::Move)
                grab.part = shape::BoxGrab::Part::Inside;
            IRect next = shape::dragBox(orig_, grab, press_, p);
            next.x1 = std::max(next.x1, next.x0 + text_box::kMinWidth);
            session_.setBox(ctx, next);
        }
    }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        pointerMove(ctx, p, info);
        if (drag_ == Drag::Create && std::hypot(p.x - press_.x, p.y - press_.y) * ctx.pxScale >= kMinDrag)
        {
            session_.open(ctx, text_box::fromDrag(press_, p));
            wake();
        }
        drag_ = Drag::None;
    }

    void cancel(ToolContext& ctx) override
    {
        if (session_.isOpen() && (drag_ == Drag::Move || drag_ == Drag::Resize))
            session_.setBox(ctx, orig_);
        drag_ = Drag::None;
    }

    void deactivate(ToolContext& ctx) override
    {
        session_.dropIfStale(ctx.art);
        session_.commit(ctx);
        drag_ = Drag::None;
        cursor_ = ToolCursor::Crosshair;
    }

    bool onKey(ToolContext& ctx, const ToolKeyEvent& e) override
    {
        session_.dropIfStale(ctx.art);
        if (e.key != ToolKey::Escape || !session_.isOpen())
            return false;
        if (!session_.editor().text().empty() && !discardArmed_)
        {
            discardArmed_ = true; // typed words are not thrown away by one stray key
            if (ctx.requests)
                ctx.requests->notice = "Press Esc again to discard the text";
            return true;
        }
        session_.discard(ctx);
        drag_ = Drag::None;
        return true;
    }

    bool onTextKey(ToolContext& ctx, const TextKeyEvent& e) override
    {
        session_.dropIfStale(ctx.art);
        if (!session_.isOpen() || !session_.shape())
            return false;
        session_.endComposing(ctx);
        const std::string before = session_.editor().text();
        text_keys::apply(session_.editor(), *session_.shape(), e, ctx.clipboard, preferredX_);
        wake();
        if (session_.editor().text() != before)
            session_.render(ctx);
        return true;
    }

    void onText(ToolContext& ctx, const std::string& utf8) override
    {
        session_.dropIfStale(ctx.art);
        if (!session_.isOpen())
            return;
        session_.dropComposing();
        session_.editor().insert(utf8, true);
        preferredX_ = -1;
        wake();
        session_.render(ctx);
    }

    void onPreedit(ToolContext& ctx, const std::string& utf8, int cursorBegin) override
    {
        session_.dropIfStale(ctx.art);
        session_.compose(ctx, utf8, cursorBegin);
        wake();
    }

    void onDoubleClick(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        session_.dropIfStale(ctx.art);
        const TextShape* text = session_.shape();
        if (!session_.isOpen() || !text || text_box::zoneAt(session_.box(), p, 0) != text_box::Zone::Inside)
            return;
        const TextPos at = session_.hit(p);
        const TextPos end = text->nextWord(at);
        session_.editor().select(text->previousWord(text->next(at)).index, end.index);
        wake();
    }

    // Once per frame.
    void refresh(ToolContext& ctx) override
    {
        session_.dropIfStale(ctx.art);
        session_.refresh(ctx);
    }

    void hover(ToolContext& ctx, Point p, const PointerInfo&) override
    {
        cursor_ = ToolCursor::Crosshair;
        if (!session_.isOpen())
            return;
        const text_box::Zone zone = text_box::zoneAt(session_.box(), p, shape::kHandleHit / ctx.pxScale);
        if (zone == text_box::Zone::Inside)
            cursor_ = ToolCursor::Text;
        else if (zone == text_box::Zone::Border)
            cursor_ = ToolCursor::Move;
    }

    ToolCursor cursor() const override { return cursor_; }
    bool editingText() const override { return session_.isOpen(); }
    bool hasPending() const override { return session_.isOpen() && !session_.editor().text().empty(); }
    std::optional<std::pair<Point, Point>> textCaret() const override { return session_.caretInPicture(); }
    void blink() { caretOn_ = !caretOn_; }

    const TextEditor& editor() const { return session_.editor(); }
    const IRect& box() const { return session_.box(); }

    void overlay(const ToolContext&, ToolOverlay& out) const override
    {
        if (drag_ == Drag::Create)
            out.dashedRect(press_, last_);
        if (session_.isOpen())
            text_overlay::add(out, session_.box(), session_.shape(), session_.editor(), session_.composing(),
                              session_.caretPos(), caretOn_);
    }

private:
    enum class Drag
    {
        None,
        Create,
        Select,
        Move,
        Resize,
    };
    static constexpr float kMinDrag = 4.0f; // on screen; less is a click, not a box

    void wake() // the caret shows at once after any action
    {
        caretOn_ = true;
        discardArmed_ = false;
    }

    TextBoxSession session_;
    IRect orig_{};
    Point press_{}, last_{};
    shape::BoxGrab grab_{};
    Drag drag_ = Drag::None;
    ToolCursor cursor_ = ToolCursor::Crosshair;
    float preferredX_ = -1;
    bool caretOn_ = true, discardArmed_ = false;
};
