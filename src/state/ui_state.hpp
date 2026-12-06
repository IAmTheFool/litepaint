#pragma once
#include "core/notice/notice.hpp"

// State that only matters to what is on screen: the message line, which dialogs
// are open, and where the pointer is. None of it is part of the document.
struct UiState
{
    Notice notice;

    // The color picker popup. `colorPickerOpenings` counts how often it was
    // opened, so its canvases can repaint when it comes back.
    bool colorPickerOpen = false;
    unsigned colorPickerOpenings = 0;
    void openColorPicker()
    {
        colorPickerOpen = true;
        ++colorPickerOpenings;
    }
    void closeColorPicker() { colorPickerOpen = false; }

    // The New dialog. `newDialogOpenings` counts how often it was opened, so it
    // can refill its fields each time.
    bool newDialogOpen = false;
    unsigned newDialogOpenings = 0;
    void openNewDialog()
    {
        newDialogOpen = true;
        ++newDialogOpenings;
    }
    void closeNewDialog() { newDialogOpen = false; }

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

private:
    float hoverX_ = 0, hoverY_ = 0;
    bool hoverValid_ = false;
};
