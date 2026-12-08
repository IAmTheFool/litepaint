#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/file_commands.hpp"
#include "ui/widgets/button.hpp"

// The "Save changes?" question as a modal dialog: a full-window
// Position::Absolute layer (zIndex above the color popup) that dims the app and
// swallows pointer events, with the panel centered on it. It shows while
// Overlay::ConfirmSave (open while an action waits) and answers through AppState:
//
//   Save        saves (to the current file, or asks where) in the background, then goes on with the
//               waiting action once the file is written; if the save is cancelled or fails, the
//               question stays
//   Don't save  goes on with the waiting action
//   Cancel      drops the waiting action (also Esc)
//
// Pinned in memory (no copy/move).
class ConfirmDialog
{
public:
    explicit ConfirmDialog(AppState& state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 200;
        overlay_.style.display = [&state] { return state.overlays().isOpen(Overlay::ConfirmSave) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        // Modal: nothing underneath sees a press or the wheel while it is up.
        // The buttons inside still get their clicks (a click goes to the view
        // that was pressed, not to whoever stopped the press).
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 14;
        panel.style.width = Size::pixel(380);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.style.borderWidth = 1.0f;
        panel.style.borderColor = Color{100, 100, 105, 255};

        Text heading;
        heading.label = std::string("Save changes?");
        heading.fontSize = 18;
        heading.color = Color{240, 240, 242};
        panel.addChild(heading);

        Text message;
        message.label = std::function<std::string()>([&state] { return state.title + " has unsaved changes."; });
        message.fontSize = 14;
        message.color = Color{200, 200, 205};
        panel.addChild(message);

        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 10;
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        row.addChild(makeButton("Save", blue, blueHover, [&state]
        {
            // The write runs in the background and the question stays up until it
            // ends. A cancelled picker or a failed save leaves the question open;
            // only a save that worked goes on with the waiting action.
            saveCommand(state, [&state](JobResult result)
            {
                if (result == JobResult::Ok)
                    state.proceed();
            });
        }));
        row.addChild(makeButton("Don't save", grey, greyHover, [&state] { state.proceed(); }));
        row.addChild(makeButton("Cancel", grey, greyHover, [&state] { state.cancelPending(); }));
        panel.addChild(std::move(row));

        overlay_.addChild(std::move(panel));
    }
    ConfirmDialog(const ConfirmDialog&) = delete;
    ConfirmDialog& operator=(const ConfirmDialog&) = delete;

    View& view() { return overlay_; }

private:
    View overlay_;
};
