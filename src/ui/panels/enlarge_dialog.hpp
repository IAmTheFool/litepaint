#pragma once
#include <string>
#include "liteui.hpp"
#include "state/selection_commands.hpp"
#include "ui/widgets/button.hpp"

// Shown when a pasted picture is larger than the page.
class EnlargeDialog
{
public:
    explicit EnlargeDialog(AppState& state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 190;
        overlay_.style.display = [&state] {
            return state.overlays().isOpen(Overlay::ConfirmEnlarge) ? Display::Flex : Display::None;
        };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(380);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;

        Text message;
        message.label = std::string("The pasted picture is larger. Enlarge the page?");
        message.fontSize = 14;
        message.color = Color{240, 240, 242};
        panel.addChild(message);

        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        row.addChild(makeButton("Enlarge", blue, blueHover, [&state] { answerEnlarge(state, true); }));
        row.addChild(makeButton("Keep size", grey, greyHover, [&state] { answerEnlarge(state, false); }));
        row.addChild(makeButton("Cancel", grey, greyHover,
                                [&state] { state.closeOverlay(Overlay::ConfirmEnlarge); }));
        panel.addChild(std::move(row));
        overlay_.addChild(std::move(panel));
    }
    EnlargeDialog(const EnlargeDialog&) = delete;
    EnlargeDialog& operator=(const EnlargeDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
