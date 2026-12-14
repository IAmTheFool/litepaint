#pragma once

// The editing keys a text box understands. Letters and punctuation arrive as
// text instead (Tool::onText).
enum class TextKey
{
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    Backspace,
    Delete,
    Enter,
    Tab,
    SelectAll,
    Copy,
    Cut,
    Paste,
    Undo,
    Redo,
    Bold,
    Italic,
    Underline,
};

struct TextKeyEvent
{
    TextKey key = TextKey::Left;
    bool shift = false; // extend the selection
    bool ctrl = false;  // by word; Home and End: the whole text
};
