#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include "core/tools/box_shape_tool.hpp"
#include "core/tools/curve_tool.hpp"
#include "core/tools/eraser_tool.hpp"
#include "core/tools/fill_tool.hpp"
#include "core/tools/hand_tool.hpp"
#include "core/tools/line_tool.hpp"
#include "core/tools/magnifier_tool.hpp"
#include "core/tools/pencil_tool.hpp"
#include "core/tools/pen_tool.hpp"
#include "core/tools/picker_tool.hpp"
#include "core/tools/polygon_tool.hpp"
#include "core/tools/select_tool.hpp"
#include "core/tools/text_tool.hpp"
#include "core/tools/tool.hpp"

// Everything the app knows about each tool, in one table. To add a tool: write
// the class, add its id to ToolId (before Count), and add ONE row below, in the
// same order. The ribbon needs its icon in ui/widgets/tool_icon_table.hpp; the
// compiler stops you if a row or an icon is missing, out of order, or reuses a
// letter.

struct ToolInfo
{
    ToolId id;
    const char* name; // in the tooltip
    char key;         // the letter that selects the tool: upper case A-Z, no modifier
    std::unique_ptr<Tool> (*make)(); // makes the one instance the ToolSet keeps
};

template <class T>
std::unique_ptr<Tool> makeTool()
{
    return std::make_unique<T>();
}

// One row per tool, in ToolId order (which is toolbox order).
inline constexpr std::array<ToolInfo, kToolCount> kToolInfos{{
    {ToolId::Pen, "Pen", 'B', makeTool<PenTool>},
    {ToolId::Pencil, "Pencil", 'P', makeTool<PencilTool>},
    {ToolId::Eraser, "Eraser", 'E', makeTool<EraserTool>},
    {ToolId::Fill, "Fill with color", 'F', makeTool<FillTool>},
    {ToolId::Picker, "Pick color", 'I', makeTool<PickerTool>},
    {ToolId::Magnifier, "Magnifier", 'M', makeTool<MagnifierTool>},
    {ToolId::Line, "Line", 'L', makeTool<LineTool>},
    {ToolId::Curve, "Curve", 'U', makeTool<CurveTool>},
    {ToolId::Shape, "Shapes", 'R', makeTool<BoxShapeTool>},
    {ToolId::Polygon, "Polygon", 'G', makeTool<PolygonTool>},
    {ToolId::Select, "Select", 'S', makeTool<SelectTool>},
    {ToolId::FreeSelect, "Free-form select", 'O', makeTool<FreeSelectTool>},
    {ToolId::Text, "Text", 'T', makeTool<TextTool>},
    {ToolId::Hand, "Hand", 'H', makeTool<HandTool>},
}};

namespace tool_detail
{
constexpr bool rowsInOrder()
{
    for (std::size_t i = 0; i < kToolCount; ++i)
        if (static_cast<std::size_t>(kToolInfos[i].id) != i)
            return false;
    return true;
}
// (A function pointer is not compared with nullptr here: GCC cannot evaluate that
// at compile time under -fsanitize=undefined. A row that was left out has the
// wrong id for its place, and rowsInOrder catches that.)
constexpr bool rowsComplete()
{
    for (const ToolInfo& t : kToolInfos)
        if (t.name == nullptr || t.name[0] == '\0')
            return false;
    return true;
}
constexpr bool keysValidAndUnique()
{
    for (std::size_t i = 0; i < kToolCount; ++i)
    {
        const char k = kToolInfos[i].key;
        if (k < 'A' || k > 'Z')
            return false;
        for (std::size_t j = i + 1; j < kToolCount; ++j)
            if (kToolInfos[j].key == k)
                return false;
    }
    return true;
}
} // namespace tool_detail

static_assert(tool_detail::rowsInOrder(),
              "kToolInfos needs exactly one row per ToolId, in the same order as the enum");
static_assert(tool_detail::rowsComplete(), "every kToolInfos row needs a name");
static_assert(tool_detail::keysValidAndUnique(), "tool keys must be distinct upper-case letters A-Z");

// The tool's name for tooltips, or "" for a value that is not a tool.
inline const char* toolName(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    return i < kToolCount ? kToolInfos[i].name : "";
}

// The letter that selects the tool (upper case; the shortcut has no modifier),
// or '\0' for a value that is not a tool.
inline char toolKey(ToolId id)
{
    const std::size_t i = static_cast<std::size_t>(id);
    return i < kToolCount ? kToolInfos[i].key : '\0';
}
