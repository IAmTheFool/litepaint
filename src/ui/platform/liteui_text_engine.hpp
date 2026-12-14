#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "liteui.hpp"
#include "core/text/text_engine.hpp"

// The TextEngine port on liteui::TextLayout (DirectWrite on Windows, Pango on
// Linux). This only translates types; all the work is liteui's.
class LiteuiTextShape final : public TextShape
{
public:
    explicit LiteuiTextShape(liteui_text::TextLayout layout) : layout_(std::move(layout)) {}

    float height() const override { return layout_.height(); }
    TextArea caret(TextPos p) const override { return area(layout_.caretRect(to(p))); }
    TextPos hit(float x, float y) const override { return from(layout_.hitTest(x, y)); }
    std::vector<TextArea> selection(std::size_t a, std::size_t b) const override
    {
        std::vector<TextArea> out;
        for (const liteui_text::TextRect& r : layout_.selectionRects(a, b))
            out.push_back(area(r));
        return out;
    }
    TextPos next(TextPos p) const override { return from(layout_.next(to(p))); }
    TextPos previous(TextPos p) const override { return from(layout_.previous(to(p))); }
    TextPos nextWord(TextPos p) const override { return from(layout_.nextWord(to(p))); }
    TextPos previousWord(TextPos p) const override { return from(layout_.previousWord(to(p))); }
    TextPos lineHome(TextPos p) const override { return from(layout_.lineHome(to(p))); }
    TextPos lineEnd(TextPos p) const override { return from(layout_.lineEnd(to(p))); }
    TextPos moveLines(TextPos p, int delta, float x) const override { return from(layout_.moveLines(to(p), delta, x)); }

    TextPixels render(Rgba8 c) const override
    {
        TextPixels out;
        try
        {
            liteui_text::TextBitmap b = layout_.rasterize(Color{c.r, c.g, c.b, c.a});
            out.x = b.x;
            out.y = b.y;
            out.image.width = b.image.width;
            out.image.height = b.image.height;
            out.image.rgba = std::move(b.image.pixels);
        }
        catch (const std::exception&) // too large, or no drawing surface: draw nothing
        {
            out = TextPixels{};
        }
        return out;
    }

private:
    static liteui_text::TextPosition to(TextPos p) { return {p.index, p.atLineEnd}; }
    static TextPos from(liteui_text::TextPosition p) { return {p.index, p.atLineEnd}; }
    static TextArea area(const liteui_text::TextRect& r) { return {r.x, r.y, r.width, r.height}; }

    liteui_text::TextLayout layout_;
};

class LiteuiTextEngine final : public TextEngine
{
public:
    std::unique_ptr<TextShape> shape(const std::string& utf8, const TextOptions& o, float width) override
    {
        liteui_text::TextFont font;
        font.family = o.family;
        font.size = o.size;
        font.weight = o.bold ? FontWeight::Bold : FontWeight::Regular;
        font.style = o.italic ? FontStyle::Italic : FontStyle::Normal;
        font.underline = o.underline;
        font.strikethrough = o.strikethrough;
        try
        {
            return std::make_unique<LiteuiTextShape>(liteui_text::TextLayout(utf8, font, {width}));
        }
        catch (const std::exception&)
        {
            return nullptr;
        }
    }
};
