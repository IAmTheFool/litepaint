#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include "liteui.hpp"

// A labeled whole-number field of the Edit Colors dialog. Typing a number calls
// `onChange(value)` with it clamped to [lo, hi]; text that is not a number is left
// alone until Enter, which hands the field back to `show`.
struct NumberField
{
    View view;
    std::shared_ptr<TextInputState> state; // so the owner can refill it when the value changes elsewhere
};

inline NumberField makeNumberField(const std::string& label, int lo, int hi, std::function<void(int)> onChange,
                                   std::function<std::string()> show)
{
    NumberField f;
    f.view.style.direction = FlexDirection::Row;
    f.view.style.alignItems = Align::Center;
    f.view.style.gap = 6;

    View box;
    box.style.width = Size::pixel(44);
    box.style.flexShrink = 0;
    Text t;
    t.label = label;
    t.fontSize = 13;
    t.color = Color{170, 170, 175};
    box.addChild(t);
    f.view.addChild(std::move(box));

    TextInput in;
    in.style.width = Size::pixel(56);
    in.style.height = Size::pixel(26);
    in.style.backgroundColor = Color{30, 30, 32, 255};
    in.fontSize = 14;
    in.textColor = Color{235, 235, 235, 255};
    in.caretColor = Color{235, 235, 235, 255};
    in.borderColor = Color{100, 100, 105, 255};
    in.onChange = [lo, hi, onChange](const std::string& text)
    {
        if (text.empty() || text.size() > 4)
            return;
        const bool negative = lo < 0 && text.front() == '-';
        if (negative && text.size() == 1)
            return;
        int v = 0;
        for (const char c : text.substr(negative ? 1 : 0))
        {
            if (c < '0' || c > '9')
                return;
            v = v * 10 + (c - '0');
        }
        onChange(std::clamp(negative ? -v : v, lo, hi));
    };
    in.onSubmit = [show, st = in.state](const std::string&)
    {
        st->text = show();
        st->cursor = st->text.size();
        st->dirty = true;
    };
    f.state = in.state;
    f.state->text = show();
    f.state->cursor = f.state->text.size();
    f.view.addChild(std::move(in));
    return f;
}
