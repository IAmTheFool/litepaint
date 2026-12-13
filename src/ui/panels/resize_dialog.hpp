#pragma once
#include <memory>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "state/image_commands.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/number_field.hpp"

// Image > Resize and Skew: the whole picture.
class ResizeDialog
{
public:
    explicit ResizeDialog(AppState& state)
    {
        struct Model
        {
            ResizeForm form;
            int skewX = 0, skewY = 0;
            unsigned seen = 0;
            std::shared_ptr<TextInputState> w, h, x, y;
        };
        auto m = std::make_shared<Model>();
        const auto put = [](const std::shared_ptr<TextInputState>& in, int v) {
            in->text = std::to_string(v);
            in->cursor = in->text.size();
            in->dirty = true;
        };

        NumberField w = makeNumberField("Width", 1, kMaxPageSize,
            [m, put](int v) { m->form.setWidth(v); if (m->form.keepAspect) put(m->h, m->form.h); },
            [m] { return std::to_string(m->form.w); });
        NumberField h = makeNumberField("Height", 1, kMaxPageSize,
            [m, put](int v) { m->form.setHeight(v); if (m->form.keepAspect) put(m->w, m->form.w); },
            [m] { return std::to_string(m->form.h); });
        NumberField x = makeNumberField("Skew H", -89, 89, [m](int v) { m->skewX = v; },
            [m] { return std::to_string(m->skewX); });
        NumberField y = makeNumberField("Skew V", -89, 89, [m](int v) { m->skewY = v; },
            [m] { return std::to_string(m->skewY); });
        m->w = w.state;
        m->h = h.state;
        m->x = x.state;
        m->y = y.state;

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
        overlay_.style.display = [&state, m, put] {
            if (!state.overlays().isOpen(Overlay::ResizeSkew))
                return Display::None;
            if (const unsigned n = state.overlays().openings(Overlay::ResizeSkew); n != m->seen)
            {
                m->seen = n;
                m->form.reset(state.artwork.width(), state.artwork.height());
                m->skewX = m->skewY = 0;
                put(m->w, 100);
                put(m->h, 100);
                put(m->x, 0);
                put(m->y, 0);
            }
            return Display::Flex;
        };

        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        const auto units = [m, put](bool percent) {
            m->form.setPercent(percent);
            put(m->w, m->form.w);
            put(m->h, m->form.h);
        };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 12;
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;

        const auto row = [] {
            View r;
            r.style.direction = FlexDirection::Row;
            r.style.gap = 10;
            return r;
        };
        View modes = row();
        modes.addChild(makeButton([m] { return std::string(m->form.percent ? "Units: Percent" : "Units: Pixels"); },
                                  grey, greyHover, [m, units](auto&&...) { units(!m->form.percent); }));
        modes.addChild(makeButton([m] { return std::string(m->form.keepAspect ? "Keep ratio: On" : "Keep ratio: Off"); },
                                  grey, greyHover, [m, put](auto&&...) {
                                      m->form.keepAspect = !m->form.keepAspect;
                                      m->form.setWidth(m->form.w);
                                      put(m->h, m->form.h);
                                  }));
        panel.addChild(std::move(modes));
        panel.addChild(std::move(w.view));
        panel.addChild(std::move(h.view));
        panel.addChild(std::move(x.view));
        panel.addChild(std::move(y.view));

        View buttons = row();
        buttons.addChild(makeButton(std::string("OK"), blue, blueHover, [&state, m](auto&&...) {
            state.closeOverlay(Overlay::ResizeSkew);
            resizeSkewImage(state, m->form.targetWidth(), m->form.targetHeight(), m->skewX, m->skewY);
        }));
        buttons.addChild(makeButton(std::string("Cancel"), grey, greyHover,
                                    [&state](auto&&...) { state.closeOverlay(Overlay::ResizeSkew); }));
        panel.addChild(std::move(buttons));
        overlay_.addChild(std::move(panel));
    }
    ResizeDialog(const ResizeDialog&) = delete;
    ResizeDialog& operator=(const ResizeDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
