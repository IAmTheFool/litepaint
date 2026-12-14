#pragma once
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/panels/ribbon_colors.hpp"
#include "ui/widgets/dropdown_button.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/toggle_button.hpp"

// The Text tab: the font of the open text box, and the colors it writes with.
inline View makeTextTab(AppState& state)
{
    auto toggle = [&state](const char* label, const char* tip, bool TextOptions::*flag)
    {
        return makeToggleButton(label, 30, [&state, flag] { return state.textOptions.*flag; },
                                [&state, flag] { state.textOptions.*flag = !(state.textOptions.*flag); }, tip);
    };

    View font;
    font.style.direction = FlexDirection::Row;
    font.style.gap = 6;
    font.addChild(makeDropdownButton(
        state, PopupId::Fonts,
        [&state]
        {
            const std::string& f = state.textOptions.family;
            return f.empty() ? std::string("Default font") : f.size() > 20 ? f.substr(0, 19) + "." : f;
        },
        170, 28, "Font"));
    font.addChild(makeDropdownButton(
        state, PopupId::TextSize,
        [&state] { return std::to_string(static_cast<int>(state.textOptions.size)) + " px"; }, 74, 28, "Size"));

    View style;
    style.style.direction = FlexDirection::Row;
    style.style.gap = 4;
    style.addChild(toggle("B", "Bold (Ctrl+B)", &TextOptions::bold));
    style.addChild(toggle("I", "Italic (Ctrl+I)", &TextOptions::italic));
    style.addChild(toggle("U", "Underline (Ctrl+U)", &TextOptions::underline));
    style.addChild(toggle("S", "Strikethrough", &TextOptions::strikethrough));

    View back;
    back.style.direction = FlexDirection::Row;
    back.style.gap = 4;
    back.addChild(makeToggleButton("Transparent", 90, [&state] { return !state.textOptions.opaque; },
                                   [&state] { state.textOptions.opaque = false; }, "The picture shows through"));
    back.addChild(makeToggleButton("Opaque", 70, [&state] { return state.textOptions.opaque; },
                                   [&state] { state.textOptions.opaque = true; }, "Fill the box with Color 2"));

    View tab;
    tab.style.direction = FlexDirection::Row;
    tab.style.alignItems = Align::Stretch;
    tab.addChild(makeGroupBox("Font", std::move(font)));
    tab.addChild(makeGroupBox("Style", std::move(style)));
    tab.addChild(makeGroupBox("Background", std::move(back)));
    tab.addChild(makeColorsGroup(state));
    return tab;
}
