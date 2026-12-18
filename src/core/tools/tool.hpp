#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include "core/brush/brush.hpp"
#include "core/document/artwork.hpp"
#include "core/geometry/point.hpp"
#include "core/shapes/shape_kind.hpp"
#include "core/text/text_key.hpp"
#include "core/text/text_options.hpp"
#include "core/tools/overlay.hpp"
#include "core/tools/pointer.hpp"

// The tools the toolbox offers. Add a new tool before `Count`; the table in
// core/tools/tool_registry.hpp (one row per tool, in this order) says the rest.
class ClipboardPort;
class TextEngine;

enum class ToolId
{
    Pen,
    Pencil,
    Eraser,
    Fill,
    Picker,
    Magnifier,
    Line,
    Curve,   // a line bent by up to two drags
    Shape,   // every box shape; which one is ToolContext::shapes
    Polygon, // click by click, closed by a double click
    Select,  // rectangle selection: move, copy, delete
    FreeSelect,
    Text,

    Hand,
    Count, // not a tool: how many there are
};

inline constexpr std::size_t kToolCount = static_cast<std::size_t>(ToolId::Count);

namespace tool_detail
{
constexpr std::array<ToolId, kToolCount> allTools()
{
    std::array<ToolId, kToolCount> all{};
    for (std::size_t i = 0; i < kToolCount; ++i)
        all[i] = static_cast<ToolId>(i);
    return all;
}
} // namespace tool_detail

// Every tool, in toolbox order (the order of the tool strip): the order of ToolId.
inline constexpr std::array<ToolId, kToolCount> kAllTools = tool_detail::allTools();

// What a tool may ASK of the app, beyond painting: a tool cannot change the colors,
// the zoom or the selected tool itself (they are not the document's), so it leaves
// a request here and AppState::applyToolRequests() carries it out after the event.
struct ColorPick
{
    ColorSlot slot = ColorSlot::Primary;
    Rgba8 color{0, 0, 0, 255};
};

struct ZoomRequest
{
    Point at;        // the document point to zoom about
    bool zoomIn = true;
};

struct ToolRequests
{
    std::optional<ColorPick> pickColor;  // set Color 1 or Color 2
    std::optional<ZoomRequest> zoom;     // one magnifier step
    bool backToPreviousTool = false;     // select the tool that was used before this one
    std::optional<std::string> notice;   // a short message for the status bar
};

// What a tool may touch while it handles an event. Built by the caller for each
// event, so the values are current: `pxScale` changes with zoom.
struct ToolContext
{
    Artwork& art;
    const Brush& brush;
    float pxScale; // logical units per document unit (Viewport::pxScale())
    // Anti-alias the eraser and the shapes. Off: hard pixels, like
    // classic Paint. The pen always smooths.
    bool smoothEdges = false;
    // The colors for THIS gesture, already chosen by the button that started it
    // (left: Color 1 and Color 2, right: the other way round). A tool paints with
    // `color`, fills with `altColor`, and never looks at buttons.
    Rgba8 color{20, 20, 20, 255};
    Rgba8 altColor{255, 255, 255, 255};
    // Where a tool leaves its requests (see ToolRequests). Null in a context built
    // without an app around it (most tests), and a tool then simply asks nothing.
    ToolRequests* requests = nullptr;
    // What the Shape tool draws.
    ShapeOptions shapes{};
    TextOptions textOptions{};           // the Text tool's font and style
    TextEngine* text = nullptr;          // text layout (a port; may be a null object)
    ClipboardPort* clipboard = nullptr;  // for cutting and pasting text
    // ColorState::transparentBack: erasing and lifting leave a transparent pixel, not Color 2.
    bool transparentBack = false;

    // What a lifted selection, a crop outside a free-form loop or an eraser leaves behind: the other
    // color (Color 2 on the left button) or, when `transparentBack`, a transparent pixel.
    Rgba8 blank() const { return transparentBack ? Rgba8{0, 0, 0, 0} : altColor; }
};

// The mouse cursor a tool wants over the picture. ui/ maps it to the real one.
enum class ToolCursor
{
    Crosshair,
    Grab,
    Arrow,
    Text, // the I-beam
    Move,
};

// A tool turns pointer events into changes of the picture. Positions are in
// document units (a pixel is one unit). A tool paints only inside an EDIT of the
// Artwork (art.beginEdit() at the press, commitEdit() when the gesture ends), so a
// whole gesture is one undo step, and only through a Painter, which records what it
// touches.
//
// One gesture is: pointerDown, any number of pointerMove, then exactly one of
// pointerUp (the pointer was released) or cancel (the gesture was abandoned, for
// example the OS took the pointer). The caller only sends moves while a gesture is
// active, and routes the whole gesture to the tool that received pointerDown, even
// if the selected tool changes in the middle.
//
// A shape being dragged is painted on the picture itself (and taken off and painted
// again as it moves), so there is no separate preview to draw.
class Tool
{
public:
    virtual ~Tool() = default;

    virtual void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void cancel(ToolContext& ctx) = 0;

    // ---- Tool API v2 (all optional) -------------------------------------------
    // The tool became the active one. Not called for the first tool at start-up.
    virtual void activate(ToolContext&) {}
    // The tool is no longer the active one: commit or drop whatever it still holds
    // (a polygon half drawn, a selection floating). Called BEFORE the next tool's
    // activate(), and by anything that replaces the picture under the tool.
    virtual void deactivate(ToolContext&) {}
    // A key while this tool is active. True when the tool used it (the caller then
    // does nothing else with it).
    virtual bool onKey(ToolContext&, const ToolKeyEvent&) { return false; }
    // A second left click in quick succession; sent after that click's pointerDown
    // and pointerUp, and only to the tool that got them.
    virtual void onDoubleClick(ToolContext&, Point, const PointerInfo&) {}
    virtual ToolCursor cursor() const { return ToolCursor::Crosshair; }
    // The pointer moved over the picture with no button down and no gesture running
    // (a polygon's rubber band follows it). Never sent during a gesture.
    virtual void hover(ToolContext&, Point, const PointerInfo&) {}
    // Whether the tool still holds work that is not a finished undo step: a shape that
    // can still be adjusted, a polygon half drawn. While true, Escape (and Undo) drop it
    // and deactivate() / Enter commit it.
    virtual bool hasPending() const { return false; }
    // Adds what to draw over the picture (selection ants, handles, rubber bands).
    // Not called while the tool has nothing to show; adds nothing by default.
    virtual void overlay(const ToolContext&, ToolOverlay&) const {}

    // Whether a left-button drag with this tool moves the view instead of
    // reaching the tool (the Hand tool). The canvas does the panning; such a
    // tool never receives pointer events.
    virtual bool pansView() const { return false; }

    // Whether the tool paints with the brush's color. The eraser does not, so
    // its stroke does not count as a color the user drew with.
    virtual bool usesColor() const { return true; }

    // Text entry. While editingText() the keyboard belongs to the tool: the
    // window's one-letter shortcuts are held back.
    virtual bool editingText() const { return false; }
    virtual void onText(ToolContext&, const std::string&) {} // typed characters, UTF-8
    virtual bool onTextKey(ToolContext&, const TextKeyEvent&) { return false; }
    // Input methods: text still being composed (empty = none), and the caret's
    // top and bottom in picture coordinates, to place their window.
    virtual void onPreedit(ToolContext&, const std::string&, int /*cursorBegin*/) {}
    virtual std::optional<std::pair<Point, Point>> textCaret() const { return std::nullopt; }
    // Once per frame: an option or color the tool is showing may have changed.
    virtual void refresh(ToolContext&) {}
};
