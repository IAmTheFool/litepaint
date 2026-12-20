#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/autosave.hpp"
#include "state/recovery_commands.hpp"
#include "ui/widgets/button.hpp"

// The start-up question after a crash: "LitePaint closed before X was saved. A copy from 3 minutes ago can
// be recovered." A modal layer like ConfirmDialog, shown while Overlay::Recover is open (open while
// AppState::recovery has a set on offer, state/recovery_commands.hpp, which also does the answering):
//
//   Recover   opens the copy as the document, unsaved, under its old name; the dialog closes when it loaded
//             (and stays, with a notice, if the copy cannot be read, so that it can be discarded)
//   Discard   deletes the copy for good; asks about the next one, if there is one
//   Not now   closes the question and keeps every copy for the next start (also Esc)
//
// zIndex 195: over Resize and Properties (190), under the "Save changes?" question (200).
// Pinned in memory (no copy/move).
class RecoveryDialog
{
public:
    explicit RecoveryDialog(AppState& state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 195;
        overlay_.style.display = [&state] { return state.overlays().isOpen(Overlay::Recover) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        // Modal: nothing underneath sees a press or the wheel while it is up.
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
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
        heading.label = std::string("Recover unsaved work?");
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        Text message;
        message.label = std::function<std::string()>([&state] { return recoverycmd::question(state, unixSeconds()); });
        message.fontSize = 14;
        message.color = Color{200, 200, 205};
        panel.addChild(message);

        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        row.addChild(makeButton("Recover", blue, blueHover, [&state] { recoverycmd::recover(state); }));
        row.addChild(makeButton("Discard", grey, greyHover, [&state] { recoverycmd::discard(state); }));
        row.addChild(makeButton("Not now", grey, greyHover, [&state] { recoverycmd::notNow(state); }));
        panel.addChild(std::move(row));

        overlay_.addChild(std::move(panel));
    }
    RecoveryDialog(const RecoveryDialog&) = delete;
    RecoveryDialog& operator=(const RecoveryDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
