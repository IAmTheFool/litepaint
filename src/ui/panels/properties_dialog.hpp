#pragma once
#include <memory>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "state/image_commands.hpp"
#include "ui/widgets/button.hpp"

// Image > Properties: canvas size (the picture is not scaled) and black and white.
class PropertiesDialog
{
public:
    explicit PropertiesDialog(AppState& state)
    {
        struct Model
        {
            int width = 1, height = 1; // pixels: switching units never rounds them
            Unit unit = Unit::Pixels;
            bool mono = false;
            unsigned seen = 0;
            std::shared_ptr<TextInputState> w, h;
        };
        auto m = std::make_shared<Model>();
        const auto refill = [](Model& model) {
            for (auto [in, px] : {std::pair{model.w, model.width}, std::pair{model.h, model.height}})
            {
                in->text = showLength(px, model.unit);
                in->cursor = in->text.size();
                in->dirty = true;
            }
        };

        const auto row = [] {
            View r;
            r.style.direction = FlexDirection::Row;
            r.style.alignItems = Align::Center;
            r.style.gap = 10;
            return r;
        };
        const auto field = [&](const std::string& label, int Model::*length, std::shared_ptr<TextInputState>& out) {
            View box;
            box.style.width = Size::pixel(50);
            Text t;
            t.label = label;
            t.fontSize = 13;
            t.color = Color{170, 170, 175};
            box.addChild(t);
            TextInput in;
            in.style.width = Size::pixel(80);
            in.style.height = Size::pixel(26);
            in.style.backgroundColor = Color{30, 30, 32, 255};
            in.fontSize = 14;
            in.textColor = Color{235, 235, 235, 255};
            in.caretColor = Color{235, 235, 235, 255};
            in.borderColor = Color{100, 100, 105, 255};
            in.onChange = [m, length](const std::string& text) {
                if (const auto px = readLength(text, m->unit))
                    (*m).*length = *px;
            };
            out = in.state;
            View r = row();
            r.addChild(std::move(box));
            r.addChild(std::move(in));
            return r;
        };

        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 190;
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };
        overlay_.style.display = [&state, m, refill] {
            if (!state.overlays().isOpen(Overlay::Properties))
                return Display::None;
            if (const unsigned n = state.overlays().openings(Overlay::Properties); n != m->seen)
            {
                m->seen = n;
                m->width = state.artwork.width();
                m->height = state.artwork.height();
                m->mono = false;
                refill(*m);
            }
            return Display::Flex;
        };

        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 12;
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.addChild(makeButton(
            [m] {
                return std::string(m->unit == Unit::Pixels   ? "Units: Pixels"
                                   : m->unit == Unit::Inches ? "Units: Inches"
                                                             : "Units: Centimeters");
            },
            grey, greyHover, [m, refill](auto&&...) {
                m->unit = static_cast<Unit>((static_cast<int>(m->unit) + 1) % 3);
                refill(*m);
            }));
        panel.addChild(field("Width", &Model::width, m->w));
        panel.addChild(field("Height", &Model::height, m->h));
        panel.addChild(makeButton(
            [m] { return std::string(m->mono ? "Colors: Black and white" : "Colors: Color"); }, grey, greyHover,
            [m](auto&&...) { m->mono = !m->mono; }));

        View buttons = row();
        buttons.addChild(makeButton(std::string("OK"), blue, blueHover, [&state, m](auto&&...) {
            state.closeOverlay(Overlay::Properties);
            applyProperties(state, m->width, m->height, m->mono);
        }));
        buttons.addChild(makeButton(std::string("Cancel"), grey, greyHover,
                                    [&state](auto&&...) { state.closeOverlay(Overlay::Properties); }));
        panel.addChild(std::move(buttons));
        overlay_.addChild(std::move(panel));
    }
    PropertiesDialog(const PropertiesDialog&) = delete;
    PropertiesDialog& operator=(const PropertiesDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
