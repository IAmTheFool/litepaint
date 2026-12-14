#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Which popup the generic Popup overlay shows. One popup is open at a time; the
// panel of each id is built once in ui/panels/popup_layer.hpp.
enum class PopupId : std::uint8_t
{
    None,
    Shapes,  // the shape gallery
    Size,    // the stroke size presets
    Context, // a context menu at the pointer: the items are in PopupState::items
    Fonts,    // the Text tab's font list
    TextSize, // and its size list
};

// One row of a context menu. `enabled` may be empty (always enabled).
struct ContextItem
{
    std::string label;
    std::function<void()> action;
    std::function<bool()> enabled;
};

// What the popup layer shows: which popup, and where its top left corner is, in
// window coordinates (under the button that opened it, or at the pointer).
struct PopupState
{
    static constexpr std::size_t kMaxItems = 13; // a context menu shows at most this many rows

    PopupId id = PopupId::None;
    float x = 0, y = 0;
    std::vector<ContextItem> items;
};
