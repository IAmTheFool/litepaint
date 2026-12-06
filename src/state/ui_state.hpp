#pragma once
#include "core/notice/notice.hpp"
#include "state/overlays.hpp"

// State that only matters to what is on screen: the message line, which popups
// and dialogs are open, and where the pointer is. None of it is part of the
// document.
struct UiState
{
    Notice notice;

    // The popups and dialogs. Read them through overlays(); open and close the
    // color picker and the New dialog with openOverlay / closeOverlay. (The
    // "Save changes?" question is driven by AppState::guard, see overlays.hpp.)
    const Overlays& overlays() const { return overlays_; }
    void openOverlay(Overlay o)
    {
        if (o != Overlay::ConfirmSave)
            overlays_.open(o);
    }
    void closeOverlay(Overlay o)
    {
        if (o != Overlay::ConfirmSave)
            overlays_.close(o);
    }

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
    float hoverX_ = 0, hoverY_ = 0;
    bool hoverValid_ = false;
};
