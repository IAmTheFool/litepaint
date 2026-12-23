#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// The popups and dialogs that can cover the window. The order IS the priority:
// a later one is shown over an earlier one (it matches their zIndex in the UI),
// takes the Escape key first, and counts as "on top".
enum class Overlay : std::uint8_t
{
    Popup,       // the generic popup (shape gallery, size list, context menu): it closes on
                 // an outside click, shortcuts still work. See PopupState
    EditColors,  // a dialog: the Edit Colors window, OK or Cancel
    NewDialog,   // a dialog: it needs an answer first
    ConfirmEnlarge, // "the pasted picture is larger": enlarge, keep the size or cancel
    ResizeSkew,  // a dialog: Image > Resize and Skew
    Properties,  // a dialog: Image > Properties
    About,       // a dialog: Help > About LitePaint (name, version, licence). Over Resize and Properties, under
                 // the start-up question
    Recover,     // a dialog at start-up: "LitePaint closed before this was saved": recover, discard or not now.
                 // Open while AppState::recovery has something on offer (state/recovery_commands.hpp)
    ConfirmSave, // the "Save changes?" question: shown over everything else but SaveOptions
    SaveOptions, // a dialog: the JPEG quality or the BMP type, asked after Save As picked the name.
                 // Over ConfirmSave: that question can be what asked for the save
};

inline constexpr std::size_t kOverlayCount = 10;

struct AppState;

// Which overlays are open, and how often each was opened. Several can be open
// at once (the "Save changes?" question comes up over an open New dialog when
// the window is closed), so this is a set, not a single value.
//
// ConfirmSave is not opened or closed by hand: it is open exactly while an
// action waits for the answer, and only AppState (guard, proceed, cancelPending)
// can change that, so the two can never disagree.
class Overlays
{
public:
    bool isOpen(Overlay o) const { return open_[index(o)]; }

    // How often `o` was opened. A view that must refill or repaint when its
    // overlay comes back compares this with the value it saw last.
    unsigned openings(Overlay o) const { return openings_[index(o)]; }

    bool any() const { return top().has_value(); }

    // A dialog (New, Edit Colors, or the "Save changes?" question) is open: it needs
    // an answer, so the file shortcuts wait. A popup alone does not count.
    bool dialogOpen() const
    {
        return isOpen(Overlay::NewDialog) || isOpen(Overlay::EditColors) || isOpen(Overlay::ConfirmSave) ||
               isOpen(Overlay::ConfirmEnlarge) || isOpen(Overlay::ResizeSkew) || isOpen(Overlay::Properties) ||
               isOpen(Overlay::About) || isOpen(Overlay::Recover) || isOpen(Overlay::SaveOptions);
    }

    // The overlay shown over all the others, if any is open.
    std::optional<Overlay> top() const
    {
        for (std::size_t i = kOverlayCount; i-- > 0;)
            if (open_[i])
                return static_cast<Overlay>(i);
        return std::nullopt;
    }

private:
    friend struct UiState;  // opens and closes every overlay but ConfirmSave
    friend struct AppState; // owns ConfirmSave

    static std::size_t index(Overlay o) { return static_cast<std::size_t>(o); }

    // Opening counts every time, even when it is already open.
    void open(Overlay o)
    {
        open_[index(o)] = true;
        ++openings_[index(o)];
    }
    void close(Overlay o) { open_[index(o)] = false; }

    std::array<bool, kOverlayCount> open_{};
    std::array<unsigned, kOverlayCount> openings_{};
};
