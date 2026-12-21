#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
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

// A size in bytes for people: "812 B", "64 KB", "96.0 MB", "1.25 GB" (1024 per step; a KB is a whole
// number, a MB has one decimal and a GB two). Rounded, and never "1024 KB": a size that rounds up to the
// next unit is shown in that unit.
inline std::string byteSizeText(std::size_t bytes)
{
    constexpr std::uint64_t kKB = 1024, kMB = kKB * 1024, kGB = kMB * 1024;
    const std::uint64_t b = bytes;
    if (b < kKB)
        return std::to_string(b) + " B";
    if (b < kMB)
    {
        const std::uint64_t kb = (b + kKB / 2) / kKB;
        if (kb < 1024)
            return std::to_string(kb) + " KB";
    }
    if (b < kGB)
    {
        const std::uint64_t tenths = (b * 10 + kMB / 2) / kMB;
        if (tenths < 10240)
            return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB";
    }
    const std::uint64_t hundredths = (b * 100 + kGB / 2) / kGB;
    const std::uint64_t cents = hundredths % 100;
    return std::to_string(hundredths / 100) + "." + (cents < 10 ? "0" : "") + std::to_string(cents) + " GB";
}

// The memory the DOCUMENT holds: every layer's pixels (4 bytes a pixel, hidden layers too) plus the
// undo steps kept so far (History::undoBytes, which counts against its own 256 MiB budget). NOT counted:
// the redo steps, the strokes of an edit still open, the screen's copy of the picture and the program
// itself, so the Task Manager's number is larger.
inline std::size_t memoryBytes(const AppState& state)
{
    std::size_t total = state.artwork.history().undoBytes();
    for (const Layer& l : state.artwork.layers())
        total += l.bitmap.byteSize();
    return total;
}

// "Memory 96.0 MB": the status bar's memory field.
inline std::string memoryText(const AppState& state)
{
    return "Memory " + byteSizeText(memoryBytes(state));
}

// One line about the document: "* title  -  816 x 1056 px  -  75%".
// (The star means unsaved changes.)
inline std::string statusText(const AppState& state)
{
    return std::string(state.dirty() ? "* " : "") + state.title + "  -  " + std::to_string(state.artwork.width()) + " x " +
           std::to_string(state.artwork.height()) + " px  -  " + zoomText(state.viewport);
}
