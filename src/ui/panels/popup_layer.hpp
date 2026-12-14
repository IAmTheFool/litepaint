#pragma once
#include <vector>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/context_menu_panel.hpp"
#include "ui/widgets/gallery_grid.hpp"
#include "ui/widgets/popup_panel.hpp"
#include "ui/widgets/shape_icon.hpp"
#include "ui/widgets/size_row.hpp"
#include "ui/widgets/text_menus.hpp"
#include "ui/widgets/tool_icon_table.hpp"

// The generic popup (Overlay::Popup): a full-window backdrop that closes the popup
// on a press outside it, with one panel per PopupId on top. Only the panel of the
// open id is shown, at the corner PopupState gives it. Hidden through
// Style::display while closed, like every overlay (architecture rule 15).
//
//   Shapes   the shape gallery: Line and the catalog's box shapes
//   Size     the four sizes of Paint's size menu
//   Context  a context menu at the pointer 
class PopupLayer
{
public:
    explicit PopupLayer(AppState& state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = kPopupZ;
        overlay_.style.display = [&state] { return state.overlays().isOpen(Overlay::Popup) ? Display::Flex : Display::None; };
        overlay_.onPointerDown = [&state](PointerEvent& e)
        {
            state.closeOverlay(Overlay::Popup);
            e.stopPropagation();
        };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        overlay_.addChild(makePopupPanel(state, PopupId::Shapes, shapeGallery(state)));
        overlay_.addChild(makePopupPanel(state, PopupId::Size, sizeList(state)));
        overlay_.addChild(makePopupPanel(state, PopupId::Context, makeContextMenuRows(state)));
        overlay_.addChild(makePopupPanel(state, PopupId::Fonts, makeFontList(state)));
        overlay_.addChild(makePopupPanel(state, PopupId::TextSize, makeTextSizeList(state)));
    }
    PopupLayer(const PopupLayer&) = delete;
    PopupLayer& operator=(const PopupLayer&) = delete;

    View& view() { return overlay_; }

private:
    // Line, Curve and Polygon, then every shape of the catalog, seven to a row.
    static View shapeGallery(AppState& state)
    {
        std::vector<GalleryCell> cells;
        for (const ToolId id : {ToolId::Line, ToolId::Curve, ToolId::Polygon})
            cells.push_back(GalleryCell{
                [id](CanvasContext& ctx, float w, float h) { toolIconFor(id)(ctx, w, h); }, toolName(id),
                [&state, id] { return state.activeTool == id; },
                [&state, id]
                {
                    state.selectTool(id);
                    state.closeOverlay(Overlay::Popup);
                }});
        for (std::size_t i = 0; i < kShapeCount; ++i)
        {
            const auto kind = static_cast<ShapeKind>(i);
            cells.push_back(GalleryCell{
                [kind](CanvasContext& ctx, float w, float h) { drawShapeIcon(ctx, kind, w, h); }, shapeName(kind),
                [&state, kind] { return state.activeTool == ToolId::Shape && state.shapes.kind == kind; },
                [&state, kind]
                {
                    state.selectShape(kind);
                    state.closeOverlay(Overlay::Popup);
                }});
        }
        return makeGalleryGrid(cells, 7, 36);
    }

    static View sizeList(AppState& state)
    {
        View col;
        col.style.direction = FlexDirection::Column;
        col.style.gap = 2;
        for (const float w : kSizePresets)
            col.addChild(makeSizeRow(state, w));
        return col;
    }

    View overlay_;
};
