#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
#include "core/selection/floating_selection.hpp"
#include "core/selection/handles.hpp"
#include "core/tools/tool.hpp"

// Rectangle or free-form selection: drag out a box or a loop, then drag inside it to move the pixels.
// Ctrl+drag moves a copy, Shift+drag leaves a trail. The pixels are only lifted
// by the first move or Delete. A press outside, Enter or a tool change commits;
// Esc puts everything back.
class SelectTool : public Tool
{
public:
    explicit SelectTool(bool freeForm = false) : freeForm_(freeForm) {}

    // ---- the Edit menu ----
    void selectAll(ToolContext& ctx);


    void invert(ToolContext& ctx);

    // Marching ants: called on a timer while a selection is shown.
    void march() { phase_ = (phase_ + 1) % 8; } // one dash period

    IRect bounds() const { return frame(); } // for the status bar
    bool hasSelection() const { return !frame().empty(); }

    // What Copy takes; empty when nothing is selected.
    Bitmap selectedImage(ToolContext& ctx);

    // A floating selection with its top-left corner at (x, y).
    void paste(ToolContext& ctx, Bitmap image, int x, int y);

    bool canCrop() const { return !inverted_ && !frame().empty(); }

    void crop(ToolContext& ctx);

    // Transparent selection: Color 2 pixels of the selection are not dropped.
    bool transparent() const { return transparent_; }
    void setTransparent(ToolContext& ctx, bool on);

    // Rotate, flip, invert colors. The whole picture is replaced outright, so a
    // rotate turns the page instead of clipping it.
    void transform(ToolContext& ctx, Transform t);

    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        drag_ = Drag::None;
        if (info.button != PointerButton::Left)
            return;
        dropIfStale(ctx.art);
        const int x = pixel(p.x), y = pixel(p.y);
        const float reach = 5.0f / ctx.pxScale; // 5 screen units at any zoom
        if (const auto h = hasHandles() ? handleAt(frame(), p, reach) : std::nullopt)
        {
            if (!floating_.alive(ctx.art) && !liftSelection(ctx))
                return;
            drag_ = Drag::Stretch;
            handle_ = *h;
            start_ = floating_.frame();
            return;
        }
        if (frame().contains(x, y) && (lifted_ || !inverted_ || mask(ctx.art).contains(x, y)))
        {
            if (!floating_.alive(ctx.art) && !liftSelection(ctx))
                return;
            if (info.mods.ctrl)
                floating_.stamp(ctx.art);
            trail_ = info.mods.shift;
            drag_ = Drag::Move;
            grabX_ = x - floating_.x();
            grabY_ = y - floating_.y();
            fromX_ = floating_.x();
            fromY_ = floating_.y();
            return;
        }
        deactivate(ctx);
        drag_ = Drag::Marquee;
        anchor_ = corner(ctx.art, p);
        if (freeForm_)
            path_.push_back(vertex(ctx.art, p));
    }

    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (drag_ == Drag::Marquee && freeForm_)
        {
            // Points a few pixels apart: enough for the shape, cheap to draw.
            const raster::Vertex v = vertex(ctx.art, p);
            if (path_.empty() || std::abs(v.x - path_.back().x) + std::abs(v.y - path_.back().y) >= 4)
                path_.push_back(v);
        }
        else if (drag_ == Drag::Marquee)
        {
            const Corner c = corner(ctx.art, p);
            selected_ = IRect{std::min(anchor_.x, c.x), std::min(anchor_.y, c.y),
                              std::max(anchor_.x, c.x), std::max(anchor_.y, c.y)};
        }
        else if (drag_ == Drag::Stretch)
            floating_.resize(ctx.art, stretched(start_, handle_, p, info.mods.shift));
        else if (drag_ == Drag::Move)
        {
            const int x = pixel(p.x) - grabX_, y = pixel(p.y) - grabY_;
            if (x == floating_.x() && y == floating_.y())
                return;
            if (trail_)
                floating_.stamp(ctx.art);
            floating_.moveTo(ctx.art, x, y);
        }
    }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        pointerMove(ctx, p, info);
        if (drag_ == Drag::Marquee && freeForm_)
            closeLoop(ctx.art);
        drag_ = Drag::None;
    }

    void cancel(ToolContext& ctx) override
    {
        if (drag_ == Drag::Marquee)
        {
            selected_ = IRect{};
            path_.clear();
        }
        else if (drag_ == Drag::Move)
            floating_.moveTo(ctx.art, fromX_, fromY_);
        else if (drag_ == Drag::Stretch)
            floating_.resize(ctx.art, start_);
        drag_ = Drag::None;
    }

    void deactivate(ToolContext& ctx) override
    {
        floating_.commit(ctx.art);
        lifted_ = false;
        selected_ = IRect{};
        inverted_ = false;
        shape_ = SelectionMask();
        path_.clear();
        drag_ = Drag::None;
    }

    bool onKey(ToolContext& ctx, const ToolKeyEvent& e) override
    {
        dropIfStale(ctx.art);
        if (frame().empty())
            return false;
        switch (e.key)
        {
        case ToolKey::Enter:
            break;
        case ToolKey::Escape:
            floating_.cancel(ctx.art);
            break;
        case ToolKey::Delete:
            if (floating_.alive(ctx.art) || liftSelection(ctx))
                floating_.erase(ctx.art);
            break;
        default:
            return false;
        }
        deactivate(ctx);
        return true;
    }

    // Only lifted pixels are unfinished work; a bare outline is not.
    bool hasPending() const override { return lifted_; }
    bool usesColor() const override { return false; }

    void overlay(const ToolContext&, ToolOverlay& out) const override;

private:
    enum class Drag
    {
        None,
        Marquee,
        Move,
        Stretch,
    };
    struct Corner
    {
        int x = 0, y = 0;
    };

    static int pixel(float v) { return static_cast<int>(std::floor(v)); }

    static raster::Vertex vertex(const Artwork& art, Point p)
    {
        return raster::Vertex{std::clamp(pixel(p.x), 0, art.width() - 1),
                              std::clamp(pixel(p.y), 0, art.height() - 1)};
    }

    // A click or a stroke of two points selects nothing.
    void closeLoop(const Artwork& art)
    {
        if (path_.size() < 3)
        {
            path_.clear();
            return;
        }
        shape_ = SelectionMask::polygon(path_, art.bitmap().bounds());
        selected_ = shape_.box();
    }

    // The pixel edge nearest the pointer, kept on the picture.
    static Corner corner(const Artwork& art, Point p)
    {
        return Corner{std::clamp(static_cast<int>(std::lround(p.x)), 0, art.width()),
                      std::clamp(static_cast<int>(std::lround(p.y)), 0, art.height())};
    }

    // An inverted outline covers the whole picture; `selected_` is then the hole.
    // Not while drawing the outline, and not on an inverted one.
    bool hasHandles() const { return !inverted_ && drag_ != Drag::Marquee && !frame().empty(); }

    IRect frame() const
    {
        if (lifted_)
            return floating_.frame();
        return inverted_ ? canvas_ : selected_;
    }

    std::optional<Rgba8> key(const ToolContext& ctx) const
    {
        return transparent_ ? std::optional<Rgba8>(ctx.altColor) : std::nullopt;
    }

    SelectionMask mask(const Artwork& art) const
    {
        const IRect canvas = art.bitmap().bounds();
        const SelectionMask m = shape_.empty() ? SelectionMask::rect(selected_, canvas) : shape_;
        return inverted_ ? m.inverted(canvas) : m;
    }

    // The hole is Color 2 (`altColor` for the left button and keys), or transparent: ctx.blank().
    bool liftSelection(ToolContext& ctx)
    {
        floating_.setTransparent(ctx.art, key(ctx));
        lifted_ = floating_.lift(ctx.art, mask(ctx.art), ctx.blank());
        return lifted_;
    }

    // New, Open or another edit ended the session behind our back.
    void dropIfStale(const Artwork& art)
    {
        if (lifted_ && !floating_.alive(art))
        {
            lifted_ = false;
            selected_ = IRect{};
            drag_ = Drag::None;
        }
    }

    FloatingSelection floating_;
    IRect selected_, canvas_;
    SelectionMask shape_;               // empty: the selection is the box itself
    std::vector<raster::Vertex> path_; // the free-form loop, for drawing
    bool freeForm_ = false;
    int phase_ = 0;
    Corner anchor_;
    Drag drag_ = Drag::None;
    Handle handle_;
    IRect start_; // the frame when a stretch began
    bool lifted_ = false, trail_ = false, inverted_ = false, transparent_ = false;
    int grabX_ = 0, grabY_ = 0, fromX_ = 0, fromY_ = 0;
};

#include "core/tools/select_tool_commands.hpp"

class FreeSelectTool final : public SelectTool
{
public:
    FreeSelectTool() : SelectTool(true) {}
};
