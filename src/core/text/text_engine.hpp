#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/image/raster_image.hpp"
#include "core/text/text_options.hpp"

// The port to the platform's text layout (docs/architecture.md, rule 20). The
// program never wraps lines or measures letters itself: joined and reordered
// scripts make that the job of DirectWrite and Pango.

// A caret position: a byte offset into the UTF-8 text. Where a line wraps one
// offset has two places on screen; atLineEnd picks the upper one.
struct TextPos
{
    std::size_t index = 0;
    bool atLineEnd = false;
    bool operator==(const TextPos&) const = default;
};

// A rectangle in pixels from the text box's top-left corner.
struct TextArea
{
    float x = 0, y = 0, w = 0, h = 0;
};

// The drawn text, straight alpha, trimmed; (x, y) is where its top-left goes.
struct TextPixels
{
    int x = 0, y = 0;
    RasterImage image;
};

// One laid-out text. It never changes: after an edit, ask for a new one.
class TextShape
{
public:
    virtual ~TextShape() = default;

    virtual float height() const = 0;
    virtual TextArea caret(TextPos pos) const = 0;
    virtual TextPos hit(float x, float y) const = 0;
    virtual std::vector<TextArea> selection(std::size_t a, std::size_t b) const = 0;

    virtual TextPos next(TextPos pos) const = 0;
    virtual TextPos previous(TextPos pos) const = 0;
    virtual TextPos nextWord(TextPos pos) const = 0;
    virtual TextPos previousWord(TextPos pos) const = 0;
    virtual TextPos lineHome(TextPos pos) const = 0;
    virtual TextPos lineEnd(TextPos pos) const = 0;
    virtual TextPos moveLines(TextPos pos, int delta, float preferredX) const = 0;

    virtual TextPixels render(Rgba8 color) const = 0;
};

class TextEngine
{
public:
    virtual ~TextEngine() = default;
    // Lines wrap at `width` pixels. nullptr when text cannot be laid out.
    virtual std::unique_ptr<TextShape> shape(const std::string& utf8, const TextOptions& options, float width) = 0;
};

class NullTextEngine final : public TextEngine
{
public:
    std::unique_ptr<TextShape> shape(const std::string&, const TextOptions&, float) override { return nullptr; }
};
