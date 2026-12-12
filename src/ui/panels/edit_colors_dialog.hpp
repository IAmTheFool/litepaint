#pragma once
#include <memory>
#include <string>
#include <vector>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "core/color/color_editor.hpp"
#include "core/color/palette.hpp"
#include "ui/color_convert.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/color_grid.hpp"
#include "ui/widgets/spectrum_views.hpp"
#include "ui/widgets/number_field.hpp"

// The Edit Colors dialog (Overlay::EditColors), a modal window like the New
// dialog: the basic colors, the custom colors, the spectrum (saturation/value
// square and hue bar), red/green/blue and hue/saturation/lightness fields, a hex
// field, "Add to Custom Colors", OK and Cancel. It edits a WORKING color
// (core/color/color_editor.hpp); only OK writes it to Color 1 or Color 2
// (UiState::editSlot). Escape and Cancel throw it away.
//
// Every frame a probe canvas (registered first, so it runs before the others)
// restarts the editor from the slot's color when the dialog was just opened, and
// refills the fields that are not being typed in when the color changed. Pinned in
// memory: the callbacks capture `this`.
class EditColorsDialog
{
public:
    EditColorsDialog(AppState& state, DamagePoller& damage) : state_(state), damage_(damage)
    {
        probeDamage_ = damage_.watch(
            [this]
            {
                sync();
                return false;
            });

        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 140;
        overlay_.style.display = [this] { return state_.overlays().isOpen(Overlay::EditColors) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); }; // modal
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 12;
        panel.style.padding = EdgeInsets{16, 18, 16, 18};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};

        Text heading;
        heading.label = std::function<std::string()>([this]
                                                     { return state_.editSlot() == ColorSlot::Primary ? std::string("Edit colors: Color 1")
                                                                                                       : std::string("Edit colors: Color 2"); });
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        View body;
        body.style.direction = FlexDirection::Row;
        body.style.gap = 18;
        body.addChild(makeLeftColumn());
        body.addChild(makeRightColumn());
        panel.addChild(std::move(body));
        panel.addChild(makeButtons());
        panel.addChild(makeProbe());
        overlay_.addChild(std::move(panel));
    }
    EditColorsDialog(const EditColorsDialog&) = delete;
    EditColorsDialog& operator=(const EditColorsDialog&) = delete;

    View& view() { return overlay_; }

private:
    static constexpr float kSquareW = 200, kSquareH = 150, kHueH = 16;

    // ---- keeping the fields in step with the working color ----
    static void setText(const std::shared_ptr<TextInputState>& st, const std::string& text)
    {
        if (st->focused || st->text == text)
            return; // never fight the user's typing
        st->text = text;
        st->cursor = text.size();
        st->dirty = true;
    }

    void sync()
    {
        const unsigned opened = state_.overlays().openings(Overlay::EditColors);
        if (opened != seenOpenings_)
        {
            seenOpenings_ = opened;
            editor_.begin(state_.colors.get(state_.editSlot()));
            seenRev_ = ~0u;
        }
        if (seenRev_ == editor_.revision() || !hexState_)
            return;
        seenRev_ = editor_.revision();
        const Rgba8 c = editor_.color();
        const Hsl h = editor_.hsl();
        setText(fields_[0], std::to_string(c.r));
        setText(fields_[1], std::to_string(c.g));
        setText(fields_[2], std::to_string(c.b));
        setText(fields_[3], std::to_string(h.h));
        setText(fields_[4], std::to_string(h.s));
        setText(fields_[5], std::to_string(h.l));
        setText(hexState_, toHex(c));
    }

    // ---- the left column: basic and custom colors ----
    static Text caption(const char* text)
    {
        Text t;
        t.label = std::string(text);
        t.fontSize = 12;
        t.color = Color{170, 170, 175};
        return t;
    }

    View makeLeftColumn()
    {
        View col;
        col.style.direction = FlexDirection::Column;
        col.style.gap = 6;
        col.addChild(caption("Basic colors"));
        col.addChild(makeColorGrid(editor_, kBasicColors.size(), 8,
                                   [](std::size_t i) { return std::optional<Rgba8>(kBasicColors[i]); }));
        col.addChild(caption("Custom colors"));
        col.addChild(makeColorGrid(editor_, CustomColors::kSlots, 8,
                                   [this](std::size_t i) { return state_.customColors.slot(i); }));
        col.addChild(makeButton("Add to Custom Colors", Color{70, 70, 75}, Color{90, 90, 96},
                                [this] { state_.customColors.add(editor_.color()); }));
        return col;
    }

    // ---- the right column: spectrum, preview, numbers ----
    View makeNumbers()
    {
        auto add = [this](View& row, std::size_t slot, NumberField f)
        {
            fields_[slot] = f.state;
            row.addChild(std::move(f.view));
        };
        auto rgb = [this](int channel) { return [this, channel](int v) { editor_.setChannel(channel, v); }; };
        auto hsl = [this](int part)
        {
            return [this, part](int v)
            {
                Hsl h = editor_.hsl();
                (part == 0 ? h.h : part == 1 ? h.s : h.l) = v;
                editor_.setHsl(h);
            };
        };
        auto shown = [this](std::size_t i) { return [this, i] { return i < 3 ? std::to_string(i == 0 ? editor_.color().r : i == 1 ? editor_.color().g : editor_.color().b)
                                                                              : std::to_string(i == 3 ? editor_.hsl().h : i == 4 ? editor_.hsl().s : editor_.hsl().l); }; };
        View grid;
        grid.style.direction = FlexDirection::Row;
        grid.style.gap = 14;
        View left, right;
        left.style.direction = right.style.direction = FlexDirection::Column;
        left.style.gap = right.style.gap = 6;
        add(left, 3, makeNumberField("Hue", 0, 359, hsl(0), shown(3)));
        add(left, 4, makeNumberField("Sat", 0, 100, hsl(1), shown(4)));
        add(left, 5, makeNumberField("Lum", 0, 100, hsl(2), shown(5)));
        add(right, 0, makeNumberField("Red", 0, 255, rgb(0), shown(0)));
        add(right, 1, makeNumberField("Green", 0, 255, rgb(1), shown(1)));
        add(right, 2, makeNumberField("Blue", 0, 255, rgb(2), shown(2)));
        grid.addChild(std::move(left));
        grid.addChild(std::move(right));
        return grid;
    }

    View makeHexRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.gap = 8;
        View preview;
        preview.style.width = Size::pixel(34);
        preview.style.height = Size::pixel(26);
        preview.style.flexShrink = 0;
        preview.style.borderRadius = 5.0f;
        preview.style.borderWidth = 1.0f;
        preview.style.borderColor = Color{110, 110, 115, 255};
        preview.style.backgroundColor = [this] { return toColor(editor_.color()); };
        row.addChild(std::move(preview));

        TextInput hex;
        hex.style.width = Size::pixel(100);
        hex.style.height = Size::pixel(26);
        hex.style.backgroundColor = Color{30, 30, 32, 255};
        hex.fontSize = 14;
        hex.textColor = Color{235, 235, 235, 255};
        hex.caretColor = Color{235, 235, 235, 255};
        hex.placeholder = "#RRGGBB";
        hex.borderColor = Color{100, 100, 105, 255};
        hex.onChange = [this](const std::string& text)
        {
            if (const auto c = parseHex(text)) // invalid text is left alone while typing
                editor_.picker().follow(*c);
        };
        hex.onSubmit = [this](const std::string&)
        {
            hexState_->focused = false; // let sync() tidy the text up to #RRGGBB
            seenRev_ = ~0u;
        };
        hexState_ = hex.state;
        row.addChild(std::move(hex));
        return row;
    }

    View makeRightColumn()
    {
        View col;
        col.style.direction = FlexDirection::Column;
        col.style.gap = 8;
        col.addChild(makeSpectrumSquare(state_, damage_, editor_, kSquareW, kSquareH));
        col.addChild(makeHueBarView(state_, damage_, editor_, kSquareW, kHueH));
        col.addChild(makeNumbers());
        col.addChild(makeHexRow());
        return col;
    }

    View makeButtons()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        row.addChild(makeButton("OK", Color{0, 110, 200}, Color{20, 130, 225},
                                [this]
                                {
                                    state_.colors.get(state_.editSlot()) = editor_.color();
                                    state_.closeOverlay(Overlay::EditColors);
                                }));
        row.addChild(makeButton("Cancel", Color{70, 70, 75}, Color{90, 90, 96},
                                [this] { state_.closeOverlay(Overlay::EditColors); }));
        return row;
    }

    // The probe's canvas: it only has to exist for its watch to be polled.
    View makeProbe()
    {
        View probe;
        probe.isCanvas = true;
        probe.style.width = Size::pixel(1);
        probe.style.height = Size::pixel(1);
        probe.onPaint = [](CanvasContext&) {};
        probe.canvasDamage = probeDamage_;
        return probe;
    }

    AppState& state_;
    DamagePoller& damage_;
    ColorEditor editor_;
    std::shared_ptr<CanvasDamage> probeDamage_;
    std::shared_ptr<TextInputState> fields_[6]; // red, green, blue, hue, saturation, lightness
    std::shared_ptr<TextInputState> hexState_;
    unsigned seenOpenings_ = ~0u, seenRev_ = ~0u;
    View overlay_;
};
