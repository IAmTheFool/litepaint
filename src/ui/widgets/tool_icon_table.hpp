#pragma once
#include <array>
#include "liteui.hpp"
#include "core/tools/tool.hpp"
#include "ui/widgets/tool_icons.hpp"
#include "ui/widgets/tool_icons_basic.hpp"

// The icon of every tool: one row per ToolId, in the same order.
struct ToolIconRow
{
    ToolId id;
    void (*paint)(CanvasContext&, float w, float h);
};

inline constexpr std::array<ToolIconRow, kToolCount> kToolIcons{{
    {ToolId::Pen, drawPenIcon},
    {ToolId::Pencil, drawPencilIcon},
    {ToolId::Eraser, drawEraserIcon},
    {ToolId::Fill, drawFillIcon},
    {ToolId::Picker, drawPickerIcon},
    {ToolId::Magnifier, drawMagnifierIcon},
    {ToolId::Line, drawLineIcon},
    {ToolId::Curve, drawCurveIcon},
    {ToolId::Shape, drawRectIcon},
    {ToolId::Polygon, drawPolygonIcon},
    {ToolId::Select, drawSelectIcon},
    {ToolId::FreeSelect, drawFreeSelectIcon},
    {ToolId::Text, drawTextIcon},
    {ToolId::Hand, drawHandIcon},
}};

namespace tool_icon_detail
{
constexpr bool iconsComplete()
{
    for (size_t i = 0; i < kToolCount; ++i)
        if (static_cast<size_t>(kToolIcons[i].id) != i) // (a missing row has the wrong id for its place)
            return false;
    return true;
}
} // namespace tool_icon_detail

static_assert(tool_icon_detail::iconsComplete(),
              "kToolIcons needs exactly one icon row per ToolId, in the same order as the enum");

// The glyph of tool `id`, for any button that shows a tool.
inline void (*toolIconFor(ToolId id))(CanvasContext&, float, float)
{
    const size_t i = static_cast<size_t>(id);
    return kToolIcons[i < kToolCount ? i : 0].paint;
}
