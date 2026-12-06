#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/panels/brush_bar.hpp"
#include "ui/panels/canvas_panel.hpp"
#include "ui/panels/color_popup.hpp"
#include "ui/panels/confirm_dialog.hpp"
#include "ui/panels/new_document_dialog.hpp"
#include "ui/panels/file_zoom_bar.hpp"
#include "ui/panels/info_bar.hpp"
#include "ui/panels/palette_bar.hpp"
#include "ui/panels/tool_strip.hpp"

// Top-level layout and wiring only. Pinned in memory (no copy/move).
class RootView
{
public:
    explicit RootView(AppState& state)
        : palette_(state), brushBar_(state), fileZoom_(state), info_(state), toolStrip_(state), canvas_(state), colorPopup_(state), newDialog_(state), confirm_(state)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.height = Size::full();
        root_.addChild(palette_.view());
        root_.addChild(brushBar_.view());
        root_.addChild(fileZoom_.view());
        root_.addChild(info_.view());

        // Under the bars: the tool strip on the left, the canvas taking the rest.
        body_.style.direction = FlexDirection::Row;
        body_.style.width = Size::full();
        body_.style.flexGrow = 1;
        body_.addChild(toolStrip_.view());
        body_.addChild(canvas_.view());
        root_.addChild(body_);

        // Last child, and zIndex 100: paints and hit-tests above everything.
        root_.addChild(colorPopup_.view());
        root_.addChild(newDialog_.view()); // zIndex 150
        root_.addChild(confirm_.view()); // above the popup (zIndex 200)
    }
    RootView(const RootView&) = delete;
    RootView& operator=(const RootView&) = delete;

    View& view() { return root_; }

private:
    PaletteBar palette_;
    BrushBar brushBar_;
    FileZoomBar fileZoom_;
    InfoBar info_;
    ToolStrip toolStrip_;
    CanvasPanel canvas_;
    ColorPopup colorPopup_;
    NewDocumentDialog newDialog_;
    ConfirmDialog confirm_;
    View body_;
    View root_;
};
