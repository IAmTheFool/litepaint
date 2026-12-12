#pragma once
#include <cmath>
#include <string>
#include "state/app_state.hpp"

// What the status bar says about the state. Presentation, so it lives beside
// AppState and not in it: the state classes hold data and operations only.

// The zoom as a percentage, e.g. "75%".
inline std::string zoomText(const Viewport& viewport)
{
    return std::to_string(std::lround(viewport.zoom() * 100.0f)) + "%";
}

// "x, y" in document units: the pixel under the pointer, so the page's top left
// pixel is "0, 0". Outside the page the numbers are negative or past the size.
// Empty when the pointer is not over the canvas.
inline std::string cursorText(const AppState& state)
{
    if (!state.hoverValid())
        return "";
    const Point p = state.hoverDoc();
    return std::to_string(static_cast<long>(std::floor(p.x))) + ", " + std::to_string(static_cast<long>(std::floor(p.y)));
}

// The title, with a star in front when there are unsaved changes: the left end of
// the status bar. (The size and the zoom have fields of their own there.)
inline std::string documentText(const AppState& state)
{
    return std::string(state.dirty() ? "* " : "") + state.title;
}

// "816 x 1056px": the size of the picture.
inline std::string imageSizeText(const AppState& state)
{
    return std::to_string(state.artwork.width()) + " x " + std::to_string(state.artwork.height()) + "px";
}

// "120 x 80px": the size of the selection, or "" when nothing is selected.
inline std::string selectionText(const AppState& state)
{
    if (!state.selectionSize)
        return "";
    return std::to_string(state.selectionSize->first) + " x " + std::to_string(state.selectionSize->second) + "px";
}

// One line about the document: "* title  -  816 x 1056 px  -  75%".
// (The star means unsaved changes.)
inline std::string statusText(const AppState& state)
{
    return std::string(state.dirty() ? "* " : "") + state.title + "  -  " + std::to_string(state.artwork.width()) + " x " +
           std::to_string(state.artwork.height()) + " px  -  " + zoomText(state.viewport);
}
