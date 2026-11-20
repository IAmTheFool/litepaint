#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "app/app_state.hpp"
#include "ui/widgets/bar.hpp"

// Third row: one line describing the document, with a pan hint.
class InfoBar
{
public:
    explicit InfoBar(AppState& state) : bar_(makeBar(28))
    {
        Text text;
        text.label = std::function<std::string()>(
            [&state]
            {
                return state.title + "  -  " + std::to_string(static_cast<int>(kPageW)) + " x " +
                       std::to_string(static_cast<int>(kPageH)) + " px  -  " +
                       std::to_string(state.drawing.strokes().size()) +
                       " strokes  -  wheel: zoom   middle / right drag: pan";
            });
        text.fontSize = 13;
        text.color = Color{200, 200, 200};
        bar_.addChild(text);
    }
    InfoBar(const InfoBar&) = delete;
    InfoBar& operator=(const InfoBar&) = delete;

    View& view() { return bar_; }

private:
    View bar_;
};
