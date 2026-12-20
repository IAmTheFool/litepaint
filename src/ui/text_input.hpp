#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"

// The one gatekeeper between the keyboard and an open text box. liteui runs
// window shortcuts BEFORE the focused view sees a key, so both the shortcuts
// and the canvas ask here first.

inline std::optional<TextKey> textKeyFor(Key key, const KeyModifiers& m)
{
    if (m.alt)
        return std::nullopt; // includes AltGr (Ctrl+Alt), which types characters
    switch (key)
    {
    case Key::Left: return TextKey::Left;
    case Key::Right: return TextKey::Right;
    case Key::Up: return TextKey::Up;
    case Key::Down: return TextKey::Down;
    case Key::Home: return TextKey::Home;
    case Key::End: return TextKey::End;
    case Key::Backspace: return TextKey::Backspace;
    case Key::Delete: return TextKey::Delete;
    case Key::Enter: return TextKey::Enter;
    case Key::Tab: return TextKey::Tab;
    default: break;
    }
    if (!m.ctrl)
        return std::nullopt;
    switch (key)
    {
    case Key::A: return TextKey::SelectAll;
    case Key::C: return TextKey::Copy;
    case Key::X: return TextKey::Cut;
    case Key::V: return TextKey::Paste;
    case Key::Z: return m.shift ? TextKey::Redo : TextKey::Undo;
    case Key::Y: return TextKey::Redo;
    case Key::B: return TextKey::Bold;
    case Key::I: return TextKey::Italic;
    case Key::U: return TextKey::Underline;
    default: return std::nullopt;
    }
}

// True when the key belongs to the text box, so nothing else may act on it.
// Ctrl+S, Ctrl+N, zooming and the like are not taken; Escape has its own path.
inline bool routeTextKey(AppState& state, Key key, const KeyModifiers& m)
{
    if (!state.editingText() || state.overlays().any() || key == Key::Escape)
        return false;
    if (const std::optional<TextKey> t = textKeyFor(key, m))
    {
        state.textKey(TextKeyEvent{*t, m.shift, m.ctrl});
        return true;
    }
    if (key >= Key::F1 && key <= Key::F12)
        return false; // types nothing: F12 (Save As) and F1 (the shortcut list) work in a text box
    return !m.ctrl && !m.alt; // a plain key types a character: see typeCodepoint
}

// A character from liteui's onTextInput.
inline void typeCodepoint(AppState& state, std::uint32_t cp)
{
    // Control characters (Tab, Enter, Backspace) come as keys instead.
    if (!state.editingText() || state.overlays().any() || cp < 0x20 || cp == 0x7F || cp > 0x10FFFF)
        return;
    std::string s;
    auto put = [&s](std::uint32_t byte) { s += static_cast<char>(static_cast<unsigned char>(byte)); };
    if (cp < 0x80)
        put(cp);
    else if (cp < 0x800)
    {
        put(0xC0 | (cp >> 6));
        put(0x80 | (cp & 0x3F));
    }
    else if (cp < 0x10000)
    {
        put(0xE0 | (cp >> 12));
        put(0x80 | ((cp >> 6) & 0x3F));
        put(0x80 | (cp & 0x3F));
    }
    else
    {
        put(0xF0 | (cp >> 18));
        put(0x80 | ((cp >> 12) & 0x3F));
        put(0x80 | ((cp >> 6) & 0x3F));
        put(0x80 | (cp & 0x3F));
    }
    state.textInput(s);
}
