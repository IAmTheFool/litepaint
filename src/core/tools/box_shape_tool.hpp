#pragma once
#include <algorithm>
#include <cmath>
#include "core/tools/box_handles.hpp"
#include "core/tools/box_shape_paint.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_style.hpp"
#include "core/tools/staged_edit.hpp"
#include "core/tools/tool.hpp"

// Every shape that is dragged out as a box; which one, and whether it has an
// outline and a fill, comes from ShapeOptions. Shift makes the box square, Alt
// draws from the center. How the shapes are painted is in box_shape_paint.hpp.
//
// EDITABLE UNTIL COMMITTED. The shape is painted on the picture while the pointer is
// down (see StagedEdit), and the release does not end the edit: the shape stays, with
// eight handles around it (overlay()), until it is committed.
//
//   drag a handle      resizes (the opposite side stays; dragging past it flips)
//   drag inside        moves the shape
//   press elsewhere    commits it, and starts the next shape there
//   Enter, deactivate  commit it (deactivate: another tool was chosen, or the
//                      picture is about to be replaced or saved)
//   Escape             drops it (and Undo does, through AppState)
//
// A drag too short to be a shape (a click) paints nothing and ends its edit at once:
// no undo step, the document is not changed. A settled shape is whole pixels.
class BoxShapeTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        dropIfStale();
        if (mode_ == Mode::Creating || mode_ == Mode::Adjusting)
            endGesture(); // a press whose release never came
        if (mode_ == Mode::Staged)
        {
            const float reach = shape::kHandleHit / std::max(ctx.pxScale, 1.0e-6f);
            const shape::BoxGrab g = shape::grabBox(px_, docPos, reach);
            if (g.part != shape::BoxGrab::Part::None)
            {
                grab_ = g;
                press_ = docPos;
                orig_ = px_;
                mode_ = Mode::Adjusting;
                return;
            }
            commitStaged(); // a press elsewhere settles the shape
        }
        start_ = docPos;
        edit_.begin(ctx);
        mode_ = Mode::Creating;
        valid_ = false;
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (mode_ == Mode::Creating)
            showNew(ctx, docPos, info.mods);
        else if (mode_ == Mode::Adjusting)
            adjustTo(docPos);
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (mode_ == Mode::Creating)
            showNew(ctx, docPos, info.mods);
        else if (mode_ == Mode::Adjusting)
            adjustTo(docPos);
        else
            return;
        endGesture();
    }

    // The gesture is abandoned: a shape being drawn goes away, one being adjusted
    // goes back to where it was.
    void cancel(ToolContext&) override
    {
        dropIfStale();
        if (mode_ == Mode::Creating)
            discard();
        else if (mode_ == Mode::Adjusting)
        {
            px_ = orig_;
            shape::paintBoxShape(edit_, shape::centerBox(px_), px_);
            mode_ = Mode::Staged;
        }
    }

    void deactivate(ToolContext&) override
    {
        dropIfStale();
        if (mode_ == Mode::Creating)
            endGesture(); // a shape too small to keep is dropped there
        commitStaged();
    }

    bool onKey(ToolContext&, const ToolKeyEvent& e) override
    {
        dropIfStale();
        if (mode_ == Mode::Idle)
            return false;
        if (e.key == ToolKey::Escape)
        {
            discard();
            return true;
        }
        if (e.key == ToolKey::Enter)
        {
            if (mode_ == Mode::Creating)
                endGesture();
            commitStaged();
            return true;
        }
        return false;
    }

    bool hasPending() const override { return staged(); }

    void overlay(const ToolContext&, ToolOverlay& out) const override
    {
        if (!staged())
            return;
        out.dashedRect(Point{static_cast<float>(px_.x0), static_cast<float>(px_.y0)},
                       Point{static_cast<float>(px_.x1), static_cast<float>(px_.y1)});
        for (const shape::HandleSpot& h : shape::kHandleSpots)
            out.handle(shape::handlePoint(px_, h));
    }

private:
    enum class Mode
    {
        Idle,
        Creating,  // the pointer is down on a new shape
        Staged,    // settled and showing its handles
        Adjusting, // the pointer is down on a handle, or inside the shape
    };

    bool staged() const { return (mode_ == Mode::Staged || mode_ == Mode::Adjusting) && edit_.alive(); }

    // The picture was replaced, or Clear closed the edit: nothing of ours is left.
    void dropIfStale()
    {
        if (mode_ != Mode::Idle && !edit_.alive())
        {
            edit_.release();
            mode_ = Mode::Idle;
        }
    }

    // The new shape of a drag from the press to `end`.
    void showNew(const ToolContext& ctx, Point end, const PointerMods& mods)
    {
        const shape::Box box = shape::makeBox(start_, end, mods.shift, mods.alt);
        const float minDist = kShapeMinDrag / ctx.pxScale;
        valid_ = box.w() >= minDist && box.h() >= minDist;
        if (valid_)
        {
            box_ = box;
            shape::paintBoxShape(edit_, box, shape::pixelBox(box));
        }
        else
            edit_.takeOff();
    }

    // The pointer moved while a handle (or the inside) is held.
    void adjustTo(Point pos)
    {
        px_ = shape::dragBox(orig_, grab_, press_, pos);
        shape::paintBoxShape(edit_, shape::centerBox(px_), px_);
    }

    // The pointer is up (or never came back): a new shape big enough is settled, a
    // click is dropped; an adjusted one is settled where it is.
    void endGesture()
    {
        if (mode_ == Mode::Creating)
        {
            if (!valid_ || !edit_.alive())
            {
                discard();
                return;
            }
            px_ = shape::pixelBox(box_);
            shape::paintBoxShape(edit_, shape::centerBox(px_), px_); // from now on it is whole pixels
        }
        mode_ = Mode::Staged;
    }

    void commitStaged()
    {
        if (mode_ == Mode::Idle)
            return;
        edit_.commit();
        mode_ = Mode::Idle;
    }

    void discard()
    {
        edit_.abort();
        mode_ = Mode::Idle;
    }

    Mode mode_ = Mode::Idle;
    StagedEdit edit_;
    Point start_;        // where the new shape was pressed
    shape::Box box_;     // the box of the drag, while it is one (before it is settled)
    bool valid_ = false; // the drag is big enough to be a shape
    IRect px_;           // the settled shape: whole pixels
    IRect orig_;         // px_ when the handle was taken
    shape::BoxGrab grab_;
    Point press_;
};
