#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include "core/geometry/irect.hpp"
#include "core/text/text_editor.hpp"
#include "core/text/text_engine.hpp"
#include "core/tools/text_preview.hpp"
#include "core/tools/tool.hpp"

// One open text box: what is typed in it, what an input method is composing,
// and its pixels on the picture. TextTool decides when it opens, moves and
// closes; this keeps the picture showing it.
class TextBoxSession
{
public:
    bool isOpen() const { return open_; }
    const IRect& box() const { return box_; }
    TextEditor& editor() { return editor_; }
    const TextEditor& editor() const { return editor_; }
    const TextShape* shape() const { return shape_.get(); }
    std::size_t composing() const { return preedit_.size(); }

    void open(ToolContext& ctx, const IRect& box)
    {
        close();
        box_ = box;
        open_ = true;
        render(ctx);
    }

    void setBox(ToolContext& ctx, const IRect& box)
    {
        if (box == box_)
            return;
        box_ = box;
        render(ctx);
    }

    // Draws afresh; call after anything that changes what the box shows.
    void render(ToolContext& ctx)
    {
        preview_.takeOff(ctx.art);
        options_ = ctx.textOptions;
        color_ = textColor(ctx);
        back_ = ctx.altColor;
        picture_ = ctx.art.session();
        std::string shown = editor_.text();
        shown.insert(editor_.caret().index, preedit_);
        shape_ = ctx.text ? ctx.text->shape(shown, options_, static_cast<float>(box_.width())) : nullptr;
        if (!shape_)
            return;
        // The box grows downward to hold what is typed.
        box_.y1 = std::max(box_.y1, box_.y0 + static_cast<int>(std::ceil(shape_->height())));
        if (shown.empty())
            return; // an empty box changes no pixel
        preview_.draw(ctx.art, box_, shape_->render(color_), options_.size, options_.opaque, back_);
        picture_ = ctx.art.session();
    }

    // The ribbon or the palette may have changed how it looks.
    void refresh(ToolContext& ctx)
    {
        if (open_ && (!(ctx.textOptions == options_) || !(textColor(ctx) == color_) || !(ctx.altColor == back_)))
            render(ctx);
    }

    // ---- Composing (input methods): shown at the caret, not yet typed ----
    void compose(ToolContext& ctx, const std::string& utf8, int cursor)
    {
        if (!open_ || (utf8.empty() && preedit_.empty()))
            return;
        if (!utf8.empty() && editor_.hasSelection())
            editor_.erase(editor_.caret().index); // composing replaces the selection
        preedit_ = utf8;
        cursor_ = cursor;
        render(ctx);
    }
    // Forgets the composing text without redrawing: the caller edits next.
    void dropComposing() { preedit_.clear(); }
    void endComposing(ToolContext& ctx) { compose(ctx, std::string(), -1); }

    // Where the caret shows: inside the composing text when there is some.
    TextPos caretPos() const
    {
        if (preedit_.empty())
            return editor_.caret();
        const std::size_t in =
            cursor_ < 0 ? preedit_.size() : std::min(preedit_.size(), static_cast<std::size_t>(cursor_));
        return TextPos{editor_.caret().index + in, false};
    }

    std::optional<std::pair<Point, Point>> caretInPicture() const
    {
        if (!open_ || !shape_)
            return std::nullopt;
        const TextArea c = shape_->caret(caretPos());
        const float x = static_cast<float>(box_.x0) + c.x, y = static_cast<float>(box_.y0) + c.y;
        return std::make_pair(Point{x, y}, Point{x, y + c.h});
    }

    TextPos hit(Point p) const
    {
        return shape_->hit(p.x - static_cast<float>(box_.x0), p.y - static_cast<float>(box_.y0));
    }

    // ---- Ending ----
    void commit(ToolContext& ctx) // keeps what shows, as one undo step
    {
        if (open_)
            preview_.keep(ctx.art);
        close();
    }
    void discard(ToolContext& ctx)
    {
        preview_.takeOff(ctx.art);
        close();
    }
    // Something else edited or replaced the picture without asking the tool to
    // finish: the box is over, and what it had painted is no longer ours.
    void dropIfStale(const Artwork& art)
    {
        if (open_ && picture_ != art.session())
            close();
    }

private:
    static Rgba8 textColor(const ToolContext& ctx) { return ctx.brush.strokeColor(ctx.color); }

    void close()
    {
        open_ = false;
        preview_.forget();
        shape_.reset();
        editor_.clear();
        preedit_.clear();
    }

    TextEditor editor_;
    std::string preedit_;
    std::unique_ptr<TextShape> shape_;
    TextPreview preview_;
    TextOptions options_;
    Rgba8 color_{}, back_{};
    IRect box_{};
    std::uint64_t picture_ = 0; // the artwork's session when last drawn
    int cursor_ = -1;           // inside preedit_
    bool open_ = false;
};
