#pragma once
#include <cstddef>
#include "core/geometry/irect.hpp"
#include "core/geometry/point.hpp"
#include "core/text/text_editor.hpp"
#include "core/text/text_engine.hpp"
#include "core/tools/box_handles.hpp"
#include "core/tools/overlay.hpp"

namespace text_overlay
{
// What is drawn over an open text box: its outline and handles, the selection
// (or, while an input method is composing, an underline below the new text) and
// the caret. `composing` is the length in bytes of the composing text.
inline void add(ToolOverlay& out, const IRect& box, const TextShape* shape, const TextEditor& editor,
                std::size_t composing, TextPos caret, bool caretOn)
{
    const Point a{static_cast<float>(box.x0), static_cast<float>(box.y0)};
    out.dashedRect(a, Point{static_cast<float>(box.x1), static_cast<float>(box.y1)});
    if (shape)
    {
        if (composing > 0)
        {
            const std::size_t from = editor.caret().index;
            for (const TextArea& r : shape->selection(from, from + composing))
                out.highlight(Point{a.x + r.x, a.y + r.y + r.h - 2}, Point{a.x + r.x + r.w, a.y + r.y + r.h});
        }
        else
        {
            for (const TextArea& r : shape->selection(editor.selectionStart(), editor.selectionEnd()))
                out.highlight(Point{a.x + r.x, a.y + r.y}, Point{a.x + r.x + r.w, a.y + r.y + r.h});
        }
        const TextArea c = shape->caret(caret);
        if (caretOn)
            out.caret(Point{a.x + c.x, a.y + c.y}, Point{a.x + c.x, a.y + c.y + c.h});
    }
    for (const shape::HandleSpot& h : shape::kHandleSpots)
        out.handle(shape::handlePoint(box, h));
}
} // namespace text_overlay
