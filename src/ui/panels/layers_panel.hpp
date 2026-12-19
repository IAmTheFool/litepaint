#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/layer_commands.hpp"
#include "ui/widgets/button.hpp"

// The Layers panel, docked right of the canvas: the stack top first, one row per layer
// (a show/hide dot, the name, the opacity), the active one lit, and under it the commands.
//
// There is a fixed pool of kMaxLayers rows, so nothing is rebuilt when a layer comes or goes: row k
// shows the layer k places from the top, and a row beyond the layer count is not displayed. Everything
// is read live from the Artwork each frame, like the rest of the UI. Opacity moves in steps of 10% with
// two buttons, so one click is one undo step (a drag would make dozens).
class LayersPanel
{
public:
    explicit LayersPanel(AppState& state)
    {
        panel_.style.direction = FlexDirection::Column;
        panel_.style.width = Size::pixel(kWidth);
        panel_.style.flexShrink = 0;
        panel_.style.gap = 6;
        panel_.style.padding = EdgeInsets{8, 8, 8, 8};
        panel_.style.backgroundColor = Color{45, 45, 48};

        Text title;
        title.label = std::string("Layers");
        title.fontSize = 14;
        title.color = Color{225, 225, 230};
        panel_.addChild(std::move(title));

        View list;
        list.style.direction = FlexDirection::Column;
        list.style.gap = 2;
        list.style.flexGrow = 1;
        list.style.flexShrink = 1;
        list.style.overflowY = Overflow::Auto;
        for (std::size_t k = 0; k < kMaxLayers; ++k)
            list.addChild(makeRow(state, k));
        panel_.addChild(std::move(list));

        panel_.addChild(makeOpacityRow(state));
        panel_.addChild(makeButtons(state, {{"Add", "Add a transparent layer above this one", &canAdd, &layercmd::add},
                                            {"Copy", "Duplicate this layer", &canAdd, &layercmd::duplicate},
                                            {"Delete", "Delete this layer", &layercmd::canDelete, &layercmd::removeActive}}));
        panel_.addChild(makeButtons(state, {{"Up", "Move this layer up", &canUp, &layercmd::moveActiveUp},
                                            {"Down", "Move this layer down", &canDown, &layercmd::moveActiveDown},
                                            {"Merge", "Merge this layer into the one below", &layercmd::canMergeDown,
                                             &layercmd::mergeActiveDown}}));
        panel_.addChild(makeButtons(state, {{"Flatten", "Make the picture one layer (hidden layers are dropped)",
                                             &layercmd::canFlatten, &layercmd::flattenAll}}));
    }
    LayersPanel(const LayersPanel&) = delete;
    LayersPanel& operator=(const LayersPanel&) = delete;

    View& view() { return panel_; }

private:
    static constexpr float kWidth = 210;
    static constexpr float kRowHeight = 28;

    struct Command
    {
        const char* label;
        const char* tip;
        bool (*enabled)(const AppState&);
        void (*run)(AppState&);
    };

    static bool canAdd(const AppState& s) { return layercmd::canAdd(s); }
    static bool canUp(const AppState& s) { return s.artwork.activeLayer() + 1 < s.artwork.layerCount(); }
    static bool canDown(const AppState& s) { return s.artwork.activeLayer() > 0; }

    // The index of the layer row `k` shows (k = 0 is the top one), when there is such a layer.
    static bool layerOf(const AppState& s, std::size_t k, std::size_t& index)
    {
        const std::size_t n = s.artwork.layerCount();
        if (k >= n)
            return false;
        index = n - 1 - k;
        return true;
    }

    static View makeRow(AppState& state, std::size_t k)
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.gap = 6;
        row.style.height = Size::pixel(kRowHeight);
        row.style.flexShrink = 0;
        row.style.padding = EdgeInsets{0, 6, 0, 6};
        row.style.borderRadius = 4.0f;
        row.style.cursor = Cursor::Pointer;
        row.style.display = [&state, k]
        {
            std::size_t i = 0;
            return layerOf(state, k, i) ? Display::Flex : Display::None;
        };
        row.style.backgroundColor = [&state, k]
        {
            std::size_t i = 0;
            const bool active = layerOf(state, k, i) && i == state.artwork.activeLayer();
            return active ? Color{58, 78, 108, 255} : Color{62, 62, 66, 255};
        };
        row.style.hoverColor = Color{80, 80, 86, 255};
        row.onClick = [&state, k](auto&&...)
        {
            std::size_t i = 0;
            if (layerOf(state, k, i))
                layercmd::select(state, i);
        };

        // The show/hide dot. Its own click, so the row is not also selected.
        View eye;
        eye.style.width = Size::pixel(22);
        eye.style.height = Size::pixel(kRowHeight);
        eye.style.flexShrink = 0;
        eye.style.justifyContent = Justify::Center;
        eye.style.alignItems = Align::Center;
        eye.style.cursor = Cursor::Pointer;
        eye.tooltip = "Show or hide this layer";
        Text dot;
        dot.fontSize = 15;
        dot.label = [&state, k]
        {
            std::size_t i = 0;
            return std::string(layerOf(state, k, i) && !state.artwork.layers()[i].visible ? "\xE2\x97\x8B" : "\xE2\x97\x8F");
        };
        dot.color = Color{225, 225, 230};
        eye.addChild(std::move(dot));
        eye.onClick = [&state, k](auto&&...)
        {
            std::size_t i = 0;
            if (layerOf(state, k, i))
                layercmd::toggleVisible(state, i);
        };
        row.addChild(std::move(eye));

        Text name;
        name.fontSize = 13;
        name.overflow = TextOverflow::Ellipsis;
        name.wrap = TextWrap::NoWrap;
        name.label = [&state, k]
        {
            std::size_t i = 0;
            return layerOf(state, k, i) ? state.artwork.layers()[i].name : std::string();
        };
        name.color = [&state, k]
        {
            std::size_t i = 0;
            const bool shown = layerOf(state, k, i) && state.artwork.layers()[i].visible;
            return shown ? Color{235, 235, 238} : Color{140, 140, 146};
        };
        name.style.flexGrow = 1;
        row.addChild(std::move(name));
        return row;
    }

    static View makeOpacityRow(AppState& state)
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.gap = 6;
        Text label;
        label.fontSize = 13;
        label.color = Color{200, 200, 205};
        label.label = [&state]
        { return "Opacity " + std::to_string(layercmd::opacityPercent(state.artwork.layers()[state.artwork.activeLayer()])) + "%"; };
        label.style.flexGrow = 1;
        row.addChild(std::move(label));
        for (const int step : {-10, 10})
        {
            View b = makeSmall(state, step < 0 ? "-" : "+", step < 0 ? "Less opaque (10%)" : "More opaque (10%)",
                               [](const AppState&) { return true; },
                               [step](AppState& s)
                               {
                                   const std::size_t i = s.artwork.activeLayer();
                                   layercmd::setOpacityPercent(s, i, layercmd::opacityPercent(s.artwork.layers()[i]) + step);
                               });
            row.addChild(std::move(b));
        }
        return row;
    }

    static View makeSmall(AppState& state, const std::string& label, const std::string& tip, std::function<bool(const AppState&)> enabled,
                          std::function<void(AppState&)> run)
    {
        const Color bg{70, 70, 75, 255}, off{52, 52, 56, 255}, hover{90, 90, 96, 255};
        View b = makeButton(label, bg, hover, [&state, enabled, run](auto&&...)
                            {
                                if (enabled(state))
                                    run(state);
                            });
        b.style.padding = EdgeInsets{4, 10, 4, 10};
        b.style.backgroundColor = [&state, enabled, bg, off] { return enabled(state) ? bg : off; };
        b.tooltip = tip;
        return b;
    }

    static View makeButtons(AppState& state, std::initializer_list<Command> commands)
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 4;
        for (const Command& c : commands)
            row.addChild(makeSmall(state, c.label, c.tip, c.enabled, c.run));
        return row;
    }

    View panel_;
};
