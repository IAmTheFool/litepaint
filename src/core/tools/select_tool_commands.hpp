#pragma once
// SelectTool's menu commands and outline. Included by select_tool.hpp, after the class.
#include "core/tools/select_tool.hpp"

inline void SelectTool::transform(ToolContext& ctx, Transform t)
{
    dropIfStale(ctx.art);
    if (frame().empty() || (inverted_ && t != Transform::InvertColors))
        return;
    if (!lifted_ && !inverted_ && shape_.empty() && selected_ == ctx.art.bitmap().bounds())
    {
        // The whole picture: every layer is turned (or inverted) alike.
        ctx.art.mapLayers([t](const Bitmap& b, std::size_t) { return transformed(b, t); });
        selected_ = ctx.art.bitmap().bounds();
        return;
    }
    if (lifted_ || liftSelection(ctx))
        floating_.transform(ctx.art, t);
}

inline void SelectTool::selectAll(ToolContext& ctx)
{
    deactivate(ctx);
    selected_ = ctx.art.bitmap().bounds();
}

inline void SelectTool::invert(ToolContext& ctx)
{
    dropIfStale(ctx.art);
    const IRect canvas = ctx.art.bitmap().bounds();
    if (frame().intersect(canvas).empty())
    {
        deactivate(ctx);
        selected_ = canvas;
        return;
    }
    if (lifted_)
    {
        // The pixels may have moved or turned: invert where they are now.
        const SelectionMask now = floating_.shape();
        const bool was = inverted_;
        deactivate(ctx);
        shape_ = was ? now.inverted(canvas) : now;
        selected_ = shape_.box();
        inverted_ = !was;
    }
    else if (!inverted_ && shape_.empty() && selected_ == canvas)
        deactivate(ctx);
    else
        inverted_ = !inverted_;
    canvas_ = canvas;
}

inline Bitmap SelectTool::selectedImage(ToolContext& ctx)
{
    dropIfStale(ctx.art);
    if (lifted_)
        return floating_.image();
    if (frame().empty())
        return {};
    const SelectionMask m = mask(ctx.art);
    return FloatingSelection::masked(ctx.art.bitmap().extract(m.box()), m);
}

inline void SelectTool::paste(ToolContext& ctx, Bitmap image, int x, int y)
{
    deactivate(ctx);
    floating_.setTransparent(ctx.art, key(ctx));
    lifted_ = floating_.paste(ctx.art, std::move(image), x, y);
}

inline void SelectTool::crop(ToolContext& ctx)
{
    dropIfStale(ctx.art);
    if (!canCrop())
        return;
    const IRect r = frame().intersect(ctx.art.bitmap().bounds());
    const SelectionMask keep = lifted_ ? floating_.shape() : shape_;
    deactivate(ctx);
    // Every layer is cut to the box; outside a free-form loop is Color 2 (or transparent) on the bottom
    // layer and transparent on the others.
    ctx.art.mapLayers(
        [&](const Bitmap& b, std::size_t i)
        {
            Bitmap out = b.extract(r);
            if (!keep.empty())
                for (int y = 0; y < out.height(); ++y)
                    for (int x = 0; x < out.width(); ++x)
                        if (!keep.contains(r.x0 + x, r.y0 + y))
                            out.at(x, y) = i > 0 ? Rgba8{0, 0, 0, 0} : ctx.blank();
            return out;
        });
}

inline void SelectTool::setTransparent(ToolContext& ctx, bool on)
{
    transparent_ = on;
    floating_.setTransparent(ctx.art, key(ctx));
}

inline void SelectTool::overlay(const ToolContext&, ToolOverlay& out) const
{
    out.phase = phase_;
    if (hasHandles())
        for (const Handle h : kHandles)
            out.handle(handlePoint(frame(), h));
    const auto outline = [&out](const IRect& r) {
        if (!r.empty())
            out.dashedRect(Point{static_cast<float>(r.x0), static_cast<float>(r.y0)},
                           Point{static_cast<float>(r.x1), static_cast<float>(r.y1)});
    };
    const auto at = [](raster::Vertex v) {
        return Point{static_cast<float>(v.x), static_cast<float>(v.y)};
    };
    if (!lifted_ && !path_.empty())
    {
        // The loop as drawn; it is shown closed once the button is up.
        const std::size_t segments = drag_ == Drag::Marquee ? path_.size() - 1 : path_.size();
        for (std::size_t i = 0; i < segments; ++i)
            out.line(at(path_[i]), at(path_[(i + 1) % path_.size()]));
        if (inverted_)
            outline(canvas_);
        return;
    }
    outline(frame());
    if (inverted_ && !lifted_)
        outline(selected_);
}
