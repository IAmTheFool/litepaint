#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "core/image/save_settings.hpp"
#include "io/file_name.hpp"
#include "state/app_state.hpp"
#include "state/save_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/slider.hpp"
#include "ui/widgets/toggle_button.hpp"

// The Save options: what Save As asks after the file name was picked, when the name alone does
// not say how to write it. A JPEG asks its quality (a slider, 1 to 100); a BMP asks its type (the
// four of Paint's Save As list, which share .bmp). It shows while Overlay::SaveOptions is open,
// over everything else (even the "Save changes?" question, which can be what asked for the save),
// and answers through state/save_commands.hpp:
//
//   Save     writes the file with the chosen settings and remembers them (Ctrl+S reuses them)
//   Cancel   writes nothing (also Esc); a "Save changes?" question that asked for this stays up
//
// What the dialog shows is a copy of the last answer, taken each time it opens, so Cancel changes
// nothing. Pinned in memory (no copy/move).
class SaveOptionsDialog
{
public:
    SaveOptionsDialog(AppState& state, DamagePoller& damage)
    {
        struct Model
        {
            SaveSettings draft;
            unsigned seen = 0;
        };
        auto m = std::make_shared<Model>();
        auto kindIs = [&state](imagefile::SaveKind k) { return state.pendingSave && state.pendingSave->kind == k; };

        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 210; // above the "Save changes?" question (200)
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };
        overlay_.style.display = [&state, m]
        {
            if (!state.overlays().isOpen(Overlay::SaveOptions))
                return Display::None;
            if (const unsigned n = state.overlays().openings(Overlay::SaveOptions); n != m->seen)
            {
                m->seen = n; // opened again: start from the last answer
                if (state.pendingSave)
                    m->draft = state.pendingSave->draft;
            }
            return Display::Flex;
        };

        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(340);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};

        Text heading;
        heading.label = std::function<std::string()>([kindIs] { return std::string(kindIs(imagefile::SaveKind::Jpeg) ? "JPEG quality" : "Bitmap type"); });
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        Text file;
        file.label = std::function<std::string()>([&state] { return state.pendingSave ? baseName(state.pendingSave->path) : std::string(); });
        file.fontSize = 13;
        file.color = Color{170, 170, 175};
        panel.addChild(file);

        // The JPEG quality.
        View jpeg;
        jpeg.style.direction = FlexDirection::Column;
        jpeg.style.gap = 8;
        jpeg.style.display = [kindIs] { return kindIs(imagefile::SaveKind::Jpeg) ? Display::Flex : Display::None; };
        View sliderRow;
        sliderRow.style.direction = FlexDirection::Row;
        sliderRow.style.alignItems = Align::Center;
        sliderRow.style.gap = 10;
        sliderRow.addChild(makeSlider(damage, 230, [m] { return qualityToSlider(m->draft.quality()); },
                                      [m](float t) { m->draft.jpegQuality = sliderToQuality(t); },
                                      [&state, kindIs] { return state.overlays().isOpen(Overlay::SaveOptions) && kindIs(imagefile::SaveKind::Jpeg); }));
        Text value;
        value.label = std::function<std::string()>([m] { return std::to_string(m->draft.quality()); });
        value.fontSize = 14;
        value.color = Color{220, 220, 225};
        sliderRow.addChild(std::move(value));
        jpeg.addChild(std::move(sliderRow));
        Text hint;
        hint.label = std::string("Higher keeps more detail and makes a bigger file.");
        hint.fontSize = 12;
        hint.color = Color{150, 150, 155};
        jpeg.addChild(std::move(hint));
        panel.addChild(std::move(jpeg));

        // The BMP type: two rows of two, the four of Paint's Save As list.
        View bmpTypes;
        bmpTypes.style.direction = FlexDirection::Column;
        bmpTypes.style.gap = 6;
        bmpTypes.style.display = [kindIs] { return kindIs(imagefile::SaveKind::Bmp) ? Display::Flex : Display::None; };
        auto typeButton = [m](ImageFormat f)
        {
            return makeToggleButton(bmpTypeName(f), 140, [m, f] { return m->draft.bmp() == f; }, [m, f] { m->draft.bmpFormat = f; },
                                    f == ImageFormat::Bmp24 ? "Full color, the biggest file" : f == ImageFormat::Bmp8 ? "At most 256 colors" : f == ImageFormat::Bmp4 ? "The 16 Windows colors" : "Black and white");
        };
        View top, bottom;
        top.style.direction = bottom.style.direction = FlexDirection::Row;
        top.style.gap = bottom.style.gap = 6;
        top.addChild(typeButton(ImageFormat::Bmp24));
        top.addChild(typeButton(ImageFormat::Bmp8));
        bottom.addChild(typeButton(ImageFormat::Bmp4));
        bottom.addChild(typeButton(ImageFormat::Bmp1));
        bmpTypes.addChild(std::move(top));
        bmpTypes.addChild(std::move(bottom));
        panel.addChild(std::move(bmpTypes));

        View buttons;
        buttons.style.direction = FlexDirection::Row;
        buttons.style.gap = 10;
        buttons.addChild(makeButton("Save", blue, blueHover, [&state, m] { confirmSaveOptions(state, m->draft); }));
        buttons.addChild(makeButton("Cancel", grey, greyHover, [&state] { cancelSaveOptions(state); }));
        panel.addChild(std::move(buttons));

        overlay_.addChild(std::move(panel));
    }
    SaveOptionsDialog(const SaveOptionsDialog&) = delete;
    SaveOptionsDialog& operator=(const SaveOptionsDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
