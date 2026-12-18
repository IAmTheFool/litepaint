#pragma once
#include <functional>
#include <memory>
#include <string>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "core/document/page_size.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/toggle_button.hpp"

// The "New document" dialog: a modal overlay (full-window Position::Absolute
// layer, zIndex 150) with size presets, width and height fields, Create and
// Cancel, and a Transparent switch for a page with no background (white each time it opens).
// Shown while Overlay::NewDialog is open. The fields start at the current page size each time
// it opens. Create does nothing while a field is invalid
// (the message says what is wrong); Esc cancels.
// Pinned in memory: the callbacks capture `this`.
class NewDocumentDialog
{
public:
    NewDocumentDialog(AppState& state, DamagePoller& damage) : state_(state), damage_(damage)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 150;
        overlay_.style.display = [this] { return state_.overlays().isOpen(Overlay::NewDialog) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); }; // modal
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(420);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};

        Text heading;
        heading.label = std::string("New document");
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        panel.addChild(makePresetRow());
        panel.addChild(makeSizeRow());
        panel.addChild(makeToggleButton("Transparent background", 190, [this] { return transparent_; },
                                        [this] { transparent_ = !transparent_; },
                                        "On: the new page is transparent (a checkerboard shows). Off: white"));

        Text problem;
        problem.label = std::function<std::string()>(
            [this]
            {
                return valid() ? std::string()
                               : "Width and height must be whole numbers from " + std::to_string(kMinPageSize) +
                                     " to " + std::to_string(kMaxPageSize) + ".";
            });
        problem.fontSize = 13;
        problem.color = Color{240, 130, 110};
        panel.addChild(problem);

        panel.addChild(makeButtonRow());
        panel.addChild(makeOpeningProbe());
        overlay_.addChild(std::move(panel));
    }
    NewDocumentDialog(const NewDocumentDialog&) = delete;
    NewDocumentDialog& operator=(const NewDocumentDialog&) = delete;

    View& view() { return overlay_; }

private:
    std::optional<int> typedWidth() const { return parsePageSize(widthState_->text); }
    std::optional<int> typedHeight() const { return parsePageSize(heightState_->text); }
    bool valid() const { return typedWidth() && typedHeight(); }

    static void setText(const std::shared_ptr<TextInputState>& st, const std::string& text)
    {
        st->text = text;
        st->cursor = text.size();
        st->dirty = true;
    }

    void setSize(int w, int h)
    {
        setText(widthState_, std::to_string(w));
        setText(heightState_, std::to_string(h));
    }

    void create()
    {
        const auto w = typedWidth(), h = typedHeight();
        if (!w || !h)
            return; // the message under the fields says why
        state_.newDocument(*w, *h, transparent_);
        state_.closeOverlay(Overlay::NewDialog);
    }

    View makePresetRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 8;
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        for (const PagePreset& p : kPagePresets)
        {
            const int w = p.width, h = p.height;
            row.addChild(makeButton(p.name, grey, greyHover, [this, w, h] { setSize(w, h); }));
        }
        return row;
    }

    TextInput makeField(std::shared_ptr<TextInputState>& stateOut)
    {
        TextInput f;
        f.style.width = Size::pixel(90);
        f.style.height = Size::pixel(28);
        f.style.backgroundColor = Color{30, 30, 32, 255};
        f.fontSize = 14;
        f.textColor = Color{235, 235, 235, 255};
        f.caretColor = Color{235, 235, 235, 255};
        f.borderColor = Color{100, 100, 105, 255};
        f.onSubmit = [this](const std::string&) { create(); };
        stateOut = f.state;
        return f;
    }

    View makeSizeRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.gap = 8;
        row.addChild(makeText("Width"));
        row.addChild(makeField(widthState_));
        row.addChild(makeText("Height"));
        row.addChild(makeField(heightState_));
        row.addChild(makeText("px"));
        return row;
    }

    static Text makeText(const std::string& s)
    {
        Text t;
        t.label = s;
        t.fontSize = 14;
        t.color = Color{200, 200, 205};
        return t;
    }

    View makeButtonRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        row.addChild(makeButton("Create", blue, blueHover, [this] { create(); }));
        row.addChild(makeButton("Cancel", grey, greyHover, [this] { state_.closeOverlay(Overlay::NewDialog); }));
        return row;
    }

    // A 1 x 1 canvas that paints nothing. Its damage watch runs every frame,
    // which is when it refills the fields after a reopen (the same trick as the
    // color popup's refresh). It never reports damage.
    View makeOpeningProbe()
    {
        View probe;
        probe.isCanvas = true;
        probe.style.width = Size::pixel(1);
        probe.style.height = Size::pixel(1);
        probe.onPaint = [](CanvasContext&) {};
        probe.canvasDamage = damage_.watch(
            [this]
            {
            if (seenOpenings_ != state_.overlays().openings(Overlay::NewDialog))
            {
                seenOpenings_ = state_.overlays().openings(Overlay::NewDialog);
                setSize(state_.artwork.width(), state_.artwork.height());
                transparent_ = false;
                widthState_->requestFocus = true;
            }
            return false;
            });
        return probe;
    }

    AppState& state_;
    DamagePoller& damage_;
    std::shared_ptr<TextInputState> widthState_, heightState_;
    unsigned seenOpenings_ = ~0u;
    bool transparent_ = false; // the Transparent switch of this opening
    View overlay_;
};
