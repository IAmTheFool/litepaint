#pragma once
#include <cmath>
#include <memory>
#include "core/document/artwork.hpp"
#include "core/document/painter.hpp"
#include "core/raster/stamp.hpp"
#include "core/tools/shape_style.hpp"
#include "core/tools/tool.hpp"

// The painting side of a shape that stays EDITABLE until it is committed (box
// shapes with handles, a polygon half drawn, a curve before its last bend).
//
// One edit of the Artwork is kept open for the whole life of the shape. The shape is
// painted on the picture by two painters (the fill, then the outline over it) and is
// moved or reshaped by taking it off again (`takeOff()` puts back the exact pixels it
// covered) and painting the new one, so what is on screen is always what a commit
// will keep. commit() ends the edit: ONE undo step. abort() puts every pixel back.
//
// While the edit is open Artwork::canUndo() is false; AppState::undo() therefore asks
// the tool to drop its pending work first (Tool::hasPending). Anything that replaces
// the picture, or starts another edit (Clear), ends this edit under the tool's feet:
// alive() then turns false and commit() and abort() do nothing, so a stale tool can
// never close, or paint into, an edit that is not its own.
class StagedEdit
{
public:
    // Starts the edit and takes the brush, the options and the smoothing flag as they
    // are now. Ends an edit this object still had open (committing it).
    void begin(ToolContext& ctx)
    {
        commit();
        artwork_ = &ctx.art;
        ctx.art.beginEdit();
        // Two painters, one per color. The fill is painted first and the outline over
        // it, so they are taken off again in the opposite order.
        fill_ = std::make_unique<Painter>(ctx.art, ctx.brush.strokeColor(ctx.altColor));
        outline_ = std::make_unique<Painter>(ctx.art, ctx.brush.strokeColor(ctx.color));
        style_.options = ctx.shapes;
        style_.width = ctx.brush.width;
        style_.smooth = ctx.smoothEdges;
        style_.stamp = raster::Stamp::round(static_cast<int>(std::lround(ctx.brush.width)));
    }

    // True while the edit begin() started is still the open one.
    bool alive() const { return outline_ != nullptr && outline_->alive(); }
    // True from begin() until commit(), abort() or release(), even when the picture
    // was replaced meanwhile.
    bool began() const { return outline_ != nullptr; }

    const ShapeStyle& style() const { return style_; }
    Painter& outline() { return *outline_; }
    Painter& fill() { return *fill_; }

    // Takes the whole shape off the picture.
    void takeOff()
    {
        if (!alive() || !fill_)
            return;
        outline_->restoreAll();
        fill_->restoreAll();
    }

    // Ends the edit, keeping the shape: one undo step (none when nothing changed).
    void commit()
    {
        if (alive())
            artwork_->commitEdit();
        release();
    }

    // Ends the edit and puts every pixel back; nothing is recorded.
    void abort()
    {
        if (alive())
            artwork_->abortEdit();
        release();
    }

    // Forgets the painters without touching the picture.
    void release()
    {
        outline_.reset();
        fill_.reset();
        artwork_ = nullptr;
    }

private:
    Artwork* artwork_ = nullptr;
    std::unique_ptr<Painter> outline_; // in the pressing button's color
    std::unique_ptr<Painter> fill_;    // in the other color
    ShapeStyle style_;
};
