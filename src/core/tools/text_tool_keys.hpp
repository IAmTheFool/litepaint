#pragma once
#include <string>
#include "core/clipboard/clipboard_port.hpp"
#include "core/text/text_editor.hpp"
#include "core/text/text_engine.hpp"
#include "core/text/text_key.hpp"

namespace text_keys
{
// Carries out one editing key. preferredX remembers the column while Up and
// Down pass through shorter lines (-1 = not moving vertically). Bold, Italic
// and Underline are options, not edits: AppState handles them.
inline void apply(TextEditor& ed, const TextShape& shape, const TextKeyEvent& e, ClipboardPort* clipboard,
                  float& preferredX)
{
    const TextPos at = ed.caret();
    const bool vertical = e.key == TextKey::Up || e.key == TextKey::Down;
    if (!vertical)
        preferredX = -1;
    else if (preferredX < 0)
        preferredX = shape.caret(at).x;

    switch (e.key)
    {
    case TextKey::Left:
    case TextKey::Right:
    {
        const bool left = e.key == TextKey::Left;
        if (ed.hasSelection() && !e.shift && !e.ctrl) // collapse to that side
            ed.moveTo(TextPos{left ? ed.selectionStart() : ed.selectionEnd(), false}, false);
        else if (left)
            ed.moveTo(e.ctrl ? shape.previousWord(at) : shape.previous(at), e.shift);
        else
            ed.moveTo(e.ctrl ? shape.nextWord(at) : shape.next(at), e.shift);
        break;
    }
    case TextKey::Up:
        ed.moveTo(shape.moveLines(at, -1, preferredX), e.shift);
        break;
    case TextKey::Down:
        ed.moveTo(shape.moveLines(at, 1, preferredX), e.shift);
        break;
    case TextKey::Home:
        ed.moveTo(e.ctrl ? TextPos{} : shape.lineHome(at), e.shift);
        break;
    case TextKey::End:
        ed.moveTo(e.ctrl ? TextPos{ed.text().size(), false} : shape.lineEnd(at), e.shift);
        break;
    case TextKey::Backspace:
        ed.erase(e.ctrl ? shape.previousWord(at).index : shape.previous(at).index);
        break;
    case TextKey::Delete:
        ed.erase(e.ctrl ? shape.nextWord(at).index : shape.next(at).index);
        break;
    case TextKey::Enter:
        ed.insert("\n", true);
        break;
    case TextKey::Tab:
        ed.insert("\t", true);
        break;
    case TextKey::SelectAll:
        ed.selectAll();
        break;
    case TextKey::Copy:
    case TextKey::Cut:
        if (clipboard && ed.hasSelection())
        {
            clipboard->setText(ed.selected());
            if (e.key == TextKey::Cut)
                ed.erase(ed.caret().index);
        }
        break;
    case TextKey::Paste:
        if (clipboard)
            ed.insert(clipboard->getText(), false);
        break;
    case TextKey::Undo:
        ed.undo();
        break;
    case TextKey::Redo:
        ed.redo();
        break;
    case TextKey::Bold:
    case TextKey::Italic:
    case TextKey::Underline:
        break;
    }
}
} // namespace text_keys
