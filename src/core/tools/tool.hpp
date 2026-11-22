#pragma once
#include <array>
#include <cstdint>
#include "core/brush/brush.hpp"
#include "core/document/drawing.hpp"
#include "core/geometry/point.hpp"

// The tools the toolbox offers.
enum class ToolId
{
    Pen,
    Eraser,
    Line,
    Rect,
    Ellipse,
    Hand,
};

// Every tool, in toolbox order (the order of the tool strip).
inline constexpr std::array<ToolId, 6> kAllTools{ToolId::Pen,  ToolId::Eraser,  ToolId::Line,
                                                 ToolId::Rect, ToolId::Ellipse, ToolId::Hand};

inline const char* toolName(ToolId id)
{
    switch (id)
    {
    case ToolId::Pen: return "Pen";
    case ToolId::Eraser: return "Eraser";
    case ToolId::Line: return "Line";
    case ToolId::Rect: return "Rectangle";
    case ToolId::Ellipse: return "Ellipse";
    case ToolId::Hand: return "Hand";
    }
    return "";
}

// The letter that selects the tool (upper case; the shortcut has no modifier).
inline char toolKey(ToolId id)
{
    switch (id)
    {
    case ToolId::Pen: return 'B';
    case ToolId::Eraser: return 'E';
    case ToolId::Line: return 'L';
    case ToolId::Rect: return 'R';
    case ToolId::Ellipse: return 'O';
    case ToolId::Hand: return 'H';
    }
    return '\0';
}

// Which button started the gesture. Mirrors the pointer buttons without using
// liteui types; ui/ converts.
enum class PointerButton
{
    None,
    Left,
    Middle,
    Right,
};

struct PointerMods
{
    bool shift = false, ctrl = false, alt = false;
};

// Everything a tool may want to know about one pointer event, with no liteui
// types in it.
struct PointerInfo
{
    PointerButton button = PointerButton::Left;
    float pressure = 0.5f; // 0..1; 0.5 for a mouse
    PointerMods mods;
    uint32_t pointerId = 1;
};

// What a tool may touch while it handles an event. Built by the caller for each
// event, so the values are current: `pxScale` changes with zoom.
struct ToolContext
{
    Drawing& drawing;
    const Brush& brush;
    float pxScale; // logical units per document unit (Viewport::pxScale())
};

// A tool turns pointer events into changes of the document, through the
// document's own operations (drawing.beginStroke(), ...), never by editing its
// data directly. Positions are in document units.
//
// One gesture is: pointerDown, any number of pointerMove, then exactly one of
// pointerUp (the pointer was released) or cancel (the gesture was abandoned,
// for example the OS took the pointer). The caller only sends moves while a
// gesture is active, and routes the whole gesture to the tool that received
// pointerDown, even if the selected tool changes in the middle.
class Tool
{
public:
    virtual ~Tool() = default;

    virtual void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) = 0;
    virtual void cancel(ToolContext& ctx) = 0;

    // Whether a left-button drag with this tool moves the view instead of
    // reaching the tool (the Hand tool). The canvas does the panning; such a
    // tool never receives pointer events.
    virtual bool pansView() const { return false; }

    // Whether the tool paints with the brush's color. The eraser does not, so
    // its stroke does not count as a color the user drew with.
    virtual bool usesColor() const { return true; }

    // A shape that is being dragged but is not in the document yet. The canvas
    // draws it on top of the picture. Null when there is nothing to show.
    // The pointer is valid until the next event sent to the tool.
    virtual const Stroke* preview() const { return nullptr; }

    // Changes whenever preview() changes, so the canvas can repaint by
    // comparing it (with !=), like the revision counters.
    virtual unsigned previewRevision() const { return 0; }
};
