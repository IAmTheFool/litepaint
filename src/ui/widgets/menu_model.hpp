#pragma once
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "liteui.hpp"

// The data behind a pull-down menu bar (File, Edit, ...). No views here: the
// views are in ui/widgets/menubar.hpp, the actual menus of Paint in
// ui/app_menus.hpp.

struct MenuItem
{
    std::string label;
    // Optional accelerator. When key != Key::Unknown it is shown right-aligned
    // in the menu AND bound as a window shortcut by installMenuShortcuts().
    Key key = Key::Unknown;
    KeyModifiers mods{};
    std::function<void()> action;
    std::function<bool()> enabled; // empty = always enabled. Also guards the shortcut.
    std::function<bool()> checked; // empty = never shows a check mark
    // Set after construction, for items whose text or presence changes while the program runs
    // (the File menu's recent files). `labelFn`, when set, is read every time the menu draws and
    // replaces `label`; `visible`, when set and false, takes the item (or separator) out of the
    // menu altogether, so it leaves no gap.
    std::function<std::string()> labelFn;
    std::function<bool()> visible;
    bool separator = false;

    MenuItem() = default;
    MenuItem(std::string label_, Key key_ = Key::Unknown, KeyModifiers mods_ = {}, std::function<void()> action_ = {},
             std::function<bool()> enabled_ = {}, std::function<bool()> checked_ = {})
        : label(std::move(label_))
        , key(key_)
        , mods(mods_)
        , action(std::move(action_))
        , enabled(std::move(enabled_))
        , checked(std::move(checked_))
    {
    }

    static MenuItem sep()
    {
        MenuItem m;
        m.separator = true;
        return m;
    }
};

struct Menu
{
    std::string title;
    std::vector<MenuItem> items;
};

// Shared by every handler (liteui copies Views, so the state lives in a
// shared_ptr that each lambda captures).
struct MenuState
{
    int open = -1;              // index of the open menu, -1 = none
    std::vector<float> x, y, h; // header boxes in window coordinates

    explicit MenuState(std::size_t menuCount) : x(menuCount, 0.f), y(menuCount, 0.f), h(menuCount, 0.f) {}

    void close() { open = -1; }

    // Closes the open menu. False when none was open (so Escape can fall
    // through to the popups and dialogs).
    bool dismiss()
    {
        if (open < 0)
            return false;
        open = -1;
        return true;
    }
};

namespace menu_detail
{
inline std::string keyName(Key k)
{
    const int v = static_cast<int>(k);
    if (k >= Key::A && k <= Key::Z)
        return std::string(1, static_cast<char>('A' + (v - static_cast<int>(Key::A))));
    if (k >= Key::N0 && k <= Key::N9)
        return std::string(1, static_cast<char>('0' + (v - static_cast<int>(Key::N0))));
    if (k >= Key::F1 && k <= Key::F12)
        return "F" + std::to_string(1 + v - static_cast<int>(Key::F1));
    switch (k)
    {
    case Key::Enter: return "Enter";
    case Key::Escape: return "Esc";
    case Key::Backspace: return "Backspace";
    case Key::Tab: return "Tab";
    case Key::Space: return "Space";
    case Key::Delete: return "Del";
    case Key::Left: return "Left";
    case Key::Right: return "Right";
    case Key::Up: return "Up";
    case Key::Down: return "Down";
    case Key::Home: return "Home";
    case Key::End: return "End";
    case Key::PageUp: return "PgUp";
    case Key::PageDown: return "PgDn";
    case Key::Minus: return "-";
    case Key::Equal: return "=";
    case Key::LeftBracket: return "[";
    case Key::RightBracket: return "]";
    case Key::Comma: return ",";
    case Key::Period: return ".";
    case Key::Slash: return "/";
    default: return "";
    }
}

// "Ctrl+Shift+S", or "" for an item without an accelerator.
inline std::string shortcutText(const MenuItem& it)
{
    if (it.key == Key::Unknown)
        return "";
    std::string s;
    if (it.mods.ctrl)
        s += "Ctrl+";
    if (it.mods.alt)
        s += "Alt+";
    if (it.mods.shift)
        s += "Shift+";
    if (it.mods.super)
        s += "Super+";
    return s + keyName(it.key);
}

inline bool isEnabled(const MenuItem& it) { return !it.enabled || it.enabled(); }
} // namespace menu_detail
