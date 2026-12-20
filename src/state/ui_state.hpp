#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include "core/raster/bitmap.hpp"
#include "core/color/color_state.hpp"
#include "core/document/canvas_resize.hpp"
#include <functional>
#include <string>
#include "core/image/save_settings.hpp"
#include "core/notice/notice.hpp"
#include "io/image_file.hpp"
#include "state/background_state.hpp"
#include "state/popup_state.hpp"
#include "state/recent_files.hpp"
#include "state/overlays.hpp"
#include "state/view_options.hpp"

// A save that picked its file name and waits for the Save options (the JPEG quality or the BMP type).
struct PendingSave
{
    std::string path;
    imagefile::SaveKind kind = imagefile::SaveKind::Jpeg;
    SaveSettings draft;                    // what the dialog starts from
    std::function<void(JobResult)> onDone; // what to do when the file is written (the "Save changes?" question goes on)
};

// State that only matters to what is on screen: the message line, which popups
// and dialogs are open, and where the pointer is. None of it is part of the
// document.
struct UiState
{
    CanvasResize canvasResize; // a canvas-size handle being dragged
    Notice notice;

    // What the wheel does over the picture (core/viewport/wheel_mapping.hpp). Off:
    // Paint's way, the wheel scrolls and Ctrl+wheel zooms. On: the wheel zooms.
    // A view setting, not part of the document.
    bool wheelZooms = false;

    // Which view aids are showing: rulers, gridlines, the status bar, the thumbnail
    // (state/view_options.hpp). Also a view setting, not part of the document.
    ViewOptions viewOptions;

    // How pictures are written, for every save of this session: the JPEG quality and the BMP type
    // that Save As asked for last (core/image/save_settings.hpp). Ctrl+S reuses them, never asks.
    SaveSettings saveSettings;

    // A Save As waiting for the Save options dialog; open exactly while Overlay::SaveOptions is
    // (state/save_commands.hpp starts and answers it).
    std::optional<PendingSave> pendingSave;
    void cancelPendingSave()
    {
        pendingSave.reset();
        closeOverlay(Overlay::SaveOptions);
    }

    // The files opened or saved last, for the File menu (state/recent_files.hpp).
    RecentFiles recent;

    // The folder of the file opened or saved last, empty before the first one (AppState::noteRecent
    // sets it). Kept in the settings file so that the next run knows it; it need not exist any more,
    // whoever uses it as a starting folder checks.
    std::string lastFolder;

    // The popups and dialogs. Read them through overlays(); open and close the
    // color picker and the New dialog with openOverlay / closeOverlay. (The
    // "Save changes?" question is driven by AppState::guard, see overlays.hpp.)
    const Overlays& overlays() const { return overlays_; }
    // Popup is opened only through openPopup / openContextMenu (it needs to know
    // which popup and where), but closeOverlay(Overlay::Popup) closes it.
    void openOverlay(Overlay o)
    {
        if (o != Overlay::ConfirmSave && o != Overlay::Popup)
            overlays_.open(o);
    }
    void closeOverlay(Overlay o)
    {
        if (o == Overlay::ConfirmSave)
            return;
        if (o == Overlay::Popup)
            popup_ = PopupState{};
        overlays_.close(o);
    }

    // ---- the generic popup ----
    const PopupState& popup() const { return popup_; }
    // Shows popup `id` with its top left corner at (x, y) in window coordinates.
    // Opening one while another is open replaces it. PopupId::None just closes.
    void openPopup(PopupId id, float x, float y)
    {
        if (id == PopupId::None)
        {
            closeOverlay(Overlay::Popup);
            return;
        }
        popup_.id = id;
        popup_.x = x;
        popup_.y = y;
        popup_.items.clear();
        overlays_.open(Overlay::Popup);
    }
    // A context menu at (x, y). At most PopupState::kMaxItems rows are kept; an
    // empty list shows nothing.
    void openContextMenu(std::vector<ContextItem> items, float x, float y)
    {
        if (items.empty())
        {
            closeOverlay(Overlay::Popup);
            return;
        }
        if (items.size() > PopupState::kMaxItems)
            items.resize(PopupState::kMaxItems);
        popup_.id = PopupId::Context;
        popup_.x = x;
        popup_.y = y;
        popup_.items = std::move(items);
        overlays_.open(Overlay::Popup);
    }
    // Runs row `i` of the open context menu (when enabled) and closes the popup.
    // The popup closes first, so an action may open another one.
    void runContextItem(std::size_t i)
    {
        if (popup_.id != PopupId::Context || i >= popup_.items.size())
            return;
        ContextItem item = popup_.items[i];
        if (item.enabled && !item.enabled())
            return;
        closeOverlay(Overlay::Popup);
        if (item.action)
            item.action();
    }

    // ---- the Edit Colors dialog ----
    // Opens the dialog for Color 1 or Color 2; the dialog starts from that color.
    void openEditColors(ColorSlot slot)
    {
        editSlot_ = slot;
        overlays_.open(Overlay::EditColors);
    }
    ColorSlot editSlot() const { return editSlot_; }

    // ---- the ribbon ----
    static constexpr int kTextTab = 2;
    int ribbonTab = 0; // 0 Home, 1 View, 2 Text

    // ---- the status bar ----
    // The size of the selection, when there is one nothing hides the field.
    std::optional<std::pair<int, int>> selectionSize;
    std::optional<Bitmap> pendingPaste; // waiting for the answer to ConfirmEnlarge

    // Where the pointer is over the canvas, in the canvas's own coordinates (what
    // the pointer events report), or nothing when it is elsewhere. Stored this
    // way, not as a document point, so the shown position stays right while the
    // view zooms or scrolls under a still pointer. Hover is not part of the
    // picture or the view: it has no revision and never repaints the canvas.
    void setHover(float x, float y)
    {
        hoverX_ = x;
        hoverY_ = y;
        hoverValid_ = true;
    }
    void clearHover() { hoverValid_ = false; }
    bool hoverValid() const { return hoverValid_; }
    float hoverX() const { return hoverX_; }
    float hoverY() const { return hoverY_; }

protected:
    Overlays overlays_; // AppState also writes ConfirmSave here

private:
    PopupState popup_;
    ColorSlot editSlot_ = ColorSlot::Primary;
    float hoverX_ = 0, hoverY_ = 0;
    bool hoverValid_ = false;
};
