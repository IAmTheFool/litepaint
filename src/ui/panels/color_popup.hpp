#pragma once
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "core/color/color_picker.hpp"
#include "ui/color_convert.hpp"

// The color picker, shown as a popup over everything else: a full-window
// Position::Absolute layer (zIndex above the rest) that swallows pointer events
// and closes the popup when the click lands outside the panel, with the panel
// on top of it. Hidden through Style::display, so it costs nothing while closed.
//
// zIndex in liteui is GLOBAL, not per parent: every absolute view in the tree is
// one layer in a single list, sorted by zIndex, for painting and for hit
// testing alike. So the panel (an absolute view inside the overlay) needs a
// HIGHER zIndex than the overlay, or the overlay would sit on top of it and
// swallow every press meant for the panel.
//
//   saturation/value square, hue bar, hex field, the colors drawn with recently
//
// The picked color goes straight to AppState::brush.color; the HSV the picker
// needs on top of that (a gray has no hue) lives in core's ColorPicker.
// Pinned in memory: the callbacks capture `this`.
class ColorPopup
{
public:
    explicit ColorPopup(AppState& state) : state_(state)
    {
        picker_.follow(state_.brush.color);

        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = kOverlayZ;
        overlay_.style.display = [this] { return state_.overlays().isOpen(Overlay::ColorPicker) ? Display::Flex : Display::None; };
        // A press outside the panel closes it, and nothing underneath (the
        // canvas, the toolbars) sees that press or the wheel.
        overlay_.onPointerDown = [this](PointerEvent& e)
        {
            state_.closeOverlay(Overlay::ColorPicker);
            e.stopPropagation();
        };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.position = Position::Absolute;
        panel.style.left = kPanelLeft;
        panel.style.top = kPanelTop;
        panel.style.zIndex = kOverlayZ + 1; // above the overlay: see the note at the top
        panel.style.width = Size::pixel(kSquareW + 2 * kPad);
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 8;
        panel.style.padding = EdgeInsets{kPad, kPad, kPad, kPad};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 8.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};
        // Presses and wheel turns on the panel's own padding must not reach the
        // backdrop behind it.
        panel.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        panel.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        panel.addChild(makeSquare());
        panel.addChild(makeHueBar());
        panel.addChild(makeHexRow());
        panel.addChild(makeRecentRow());
        overlay_.addChild(std::move(panel));
    }
    ColorPopup(const ColorPopup&) = delete;
    ColorPopup& operator=(const ColorPopup&) = delete;

    View& view() { return overlay_; }

private:
    // Under the first toolbar, at the left edge where the color button is.
    static constexpr int kOverlayZ = 100;
    static constexpr float kPanelLeft = 12, kPanelTop = 52, kPad = 10;
    static constexpr float kSquareW = 200, kSquareH = 150, kHueH = 16;

    // The brush color as the picker has it now (alpha stays the brush's own).
    void applyPickerToBrush()
    {
        Rgba8 c = picker_.color();
        c.a = state_.brush.color.a;
        state_.brush.color = c;
        setHexText();
    }

    void applyColor(const Rgba8& c)
    {
        picker_.follow(c);
        Rgba8 n = c;
        n.a = state_.brush.color.a;
        state_.brush.color = n;
    }

    void setHexText()
    {
        hexState_->text = toHex(state_.brush.color);
        hexState_->cursor = hexState_->text.size();
        hexState_->dirty = true;
    }

    // Called every frame by the canvases' dirty sources while the popup is
    // visible: follows color changes made elsewhere, and repaints after a reopen.
    bool refresh(unsigned& lastPickerRev, unsigned& lastOpening)
    {
        picker_.follow(state_.brush.color);
        if (hexState_ && !hexState_->focused && hexState_->text != toHex(state_.brush.color))
            setHexText();
        const bool dirty = lastPickerRev != picker_.revision() || lastOpening != state_.overlays().openings(Overlay::ColorPicker);
        lastPickerRev = picker_.revision();
        lastOpening = state_.overlays().openings(Overlay::ColorPicker);
        return dirty;
    }

    // ---- saturation / value square ----
    View makeSquare()
    {
        View v;
        v.isCanvas = true;
        v.style.width = Size::pixel(kSquareW);
        v.style.height = Size::pixel(kSquareH);
        v.style.flexShrink = 0;
        v.style.cursor = Cursor::Crosshair;
        v.onPaint = [this](CanvasContext& ctx) { paintSquare(ctx); };
        v.canvasDirtySource = [this] { return refresh(squareRev_, squareOpening_); };
        auto pick = [this](const PointerEvent& e)
        {
            picker_.pickSquare(e.x, e.y, kSquareW, kSquareH);
            applyPickerToBrush();
        };
        v.onPointerDown = [this, pick](PointerEvent& e)
        {
            draggingSquare_ = true;
            pick(e);
            e.stopPropagation();
        };
        v.onPointerMove = [this, pick](PointerEvent& e)
        {
            if (draggingSquare_ && e.held(MouseButton::Left))
                pick(e);
        };
        v.onPointerUp = [this](PointerEvent&) { draggingSquare_ = false; };
        v.onPointerCancel = [this](PointerEvent&) { draggingSquare_ = false; };
        return v;
    }

    void paintSquare(CanvasContext& ctx)
    {
        const float w = ctx.width(), h = ctx.height();
        const Hsv& hsv = picker_.hsv();
        ctx.setFillColor(toColor(toRgba(Hsv{hsv.h, 1, 1})));
        ctx.fillRect(0, 0, w, h);
        CanvasGradient toWhite = CanvasGradient::linear(0, 0, w, 0); // saturation
        toWhite.addColorStop(0, Color{255, 255, 255, 255});
        toWhite.addColorStop(1, Color{255, 255, 255, 0});
        ctx.setFillGradient(toWhite);
        ctx.fillRect(0, 0, w, h);
        CanvasGradient toBlack = CanvasGradient::linear(0, 0, 0, h); // value
        toBlack.addColorStop(0, Color{0, 0, 0, 0});
        toBlack.addColorStop(1, Color{0, 0, 0, 255});
        ctx.setFillGradient(toBlack);
        ctx.fillRect(0, 0, w, h);

        ctx.beginPath(); // the marker: a ring that shows on any color
        ctx.arc(hsv.s * w, (1.0f - hsv.v) * h, 6, 0, 6.2831853f);
        ctx.setStrokeColor(Color{0, 0, 0, 255});
        ctx.setLineWidth(3);
        ctx.stroke();
        ctx.setStrokeColor(Color{255, 255, 255, 255});
        ctx.setLineWidth(1.5f);
        ctx.stroke();
    }

    // ---- hue bar ----
    View makeHueBar()
    {
        View v;
        v.isCanvas = true;
        v.style.width = Size::pixel(kSquareW);
        v.style.height = Size::pixel(kHueH);
        v.style.flexShrink = 0;
        v.style.cursor = Cursor::Crosshair;
        v.onPaint = [this](CanvasContext& ctx) { paintHueBar(ctx); };
        v.canvasDirtySource = [this] { return refresh(hueRev_, hueOpening_); };
        auto pick = [this](const PointerEvent& e)
        {
            picker_.pickHue(e.x, kSquareW);
            applyPickerToBrush();
        };
        v.onPointerDown = [this, pick](PointerEvent& e)
        {
            draggingHue_ = true;
            pick(e);
            e.stopPropagation();
        };
        v.onPointerMove = [this, pick](PointerEvent& e)
        {
            if (draggingHue_ && e.held(MouseButton::Left))
                pick(e);
        };
        v.onPointerUp = [this](PointerEvent&) { draggingHue_ = false; };
        v.onPointerCancel = [this](PointerEvent&) { draggingHue_ = false; };
        return v;
    }

    void paintHueBar(CanvasContext& ctx)
    {
        const float w = ctx.width(), h = ctx.height();
        CanvasGradient g = CanvasGradient::linear(0, 0, w, 0);
        for (int i = 0; i <= 6; ++i)
            g.addColorStop(static_cast<float>(i) / 6.0f, toColor(toRgba(Hsv{i * 60.0f, 1, 1})));
        ctx.setFillGradient(g);
        ctx.fillRect(0, 0, w, h);

        const float x = picker_.hsv().h / 360.0f * w; // the marker: a bar with an outline
        ctx.setFillColor(Color{0, 0, 0, 255});
        ctx.fillRect(x - 2.5f, 0, 5, h);
        ctx.setFillColor(Color{255, 255, 255, 255});
        ctx.fillRect(x - 1.0f, 0, 2, h);
    }

    // ---- preview swatch and hex field ----
    View makeHexRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.gap = 8;

        View preview;
        preview.style.width = Size::pixel(26);
        preview.style.height = Size::pixel(26);
        preview.style.flexShrink = 0;
        preview.style.borderRadius = 6.0f;
        preview.style.borderWidth = 1.0f;
        preview.style.borderColor = Color{110, 110, 115, 255};
        preview.style.backgroundColor = [this] { return toColor(state_.brush.color); };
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
        hex.text = toHex(state_.brush.color);
        hex.onChange = [this](const std::string& text)
        {
            if (auto c = parseHex(text)) // invalid text is left alone while typing
                applyColor(*c);
        };
        hex.onSubmit = [this](const std::string&) { setHexText(); }; // tidy up to #RRGGBB
        hexState_ = hex.state;
        hexState_->text = toHex(state_.brush.color);
        hexState_->cursor = hexState_->text.size();
        row.addChild(std::move(hex));
        return row;
    }

    // ---- recent colors ----
    View makeRecentRow()
    {
        View col;
        col.style.direction = FlexDirection::Column;
        col.style.gap = 4;

        Text label;
        label.label = std::string("Recent");
        label.fontSize = 12;
        label.color = Color{170, 170, 175};
        col.addChild(label);

        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 4;
        for (size_t i = 0; i < RecentColors::kMax; ++i)
        {
            View slot;
            slot.style.width = Size::pixel(16);
            slot.style.height = Size::pixel(16);
            slot.style.flexShrink = 0;
            slot.style.borderRadius = 4.0f;
            slot.style.borderWidth = 1.0f;
            slot.style.borderColor = Color{110, 110, 115, 255};
            slot.style.cursor = Cursor::Pointer;
            slot.style.display = [this, i]
            { return i < state_.recentColors.colors().size() ? Display::Flex : Display::None; };
            slot.style.backgroundColor = [this, i]
            {
                const auto& r = state_.recentColors.colors();
                return i < r.size() ? toColor(r[i]) : Color{0, 0, 0, 0};
            };
            slot.onClick = [this, i]
            {
                const auto& r = state_.recentColors.colors();
                if (i < r.size())
                {
                    applyColor(r[i]);
                    setHexText();
                }
            };
            row.addChild(std::move(slot));
        }
        col.addChild(std::move(row));
        return col;
    }

    AppState& state_;
    ColorPicker picker_;
    std::shared_ptr<TextInputState> hexState_;
    unsigned squareRev_ = ~0u, squareOpening_ = ~0u;
    unsigned hueRev_ = ~0u, hueOpening_ = ~0u;
    bool draggingSquare_ = false, draggingHue_ = false;
    View overlay_;
};