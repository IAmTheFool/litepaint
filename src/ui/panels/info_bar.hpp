#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/status_text.hpp"
#include "ui/widgets/bar.hpp"

// Third row, the status bar: the document line on the left (title, size, zoom,
// strokes), the pointer position in document units, and a pan hint on the right.
// All of it is read live from AppState, so nothing is rebuilt.
class InfoBar
{
public:
    explicit InfoBar(AppState& state) : bar_(makeBar(28))
    {
        bar_.addChild(makeText([&state] { return statusText(state); }));

        View spacer;
        spacer.style.flexGrow = 1;
        bar_.addChild(std::move(spacer));

        // A fixed-width box, so the text on its right does not jitter while the
        // numbers change length.
        View cursor;
        cursor.style.width = Size::pixel(120);
        cursor.style.flexShrink = 0;
        cursor.addChild(makeText([&state] { return cursorText(state); }));
        bar_.addChild(std::move(cursor));

        bar_.addChild(makeText([] { return std::string("wheel: zoom   middle / right drag: pan"); }));
    }
    InfoBar(const InfoBar&) = delete;
    InfoBar& operator=(const InfoBar&) = delete;

    View& view() { return bar_; }

private:
    static Text makeText(std::function<std::string()> label)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = 13;
        t.color = Color{200, 200, 200};
        return t;
    }

    View bar_;
};
