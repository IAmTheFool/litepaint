#pragma once
#include "liteui.hpp"
#include "app/app_state.hpp"
#include "ui/panels/canvas_panel.hpp"
#include "ui/panels/file_zoom_bar.hpp"
#include "ui/panels/info_bar.hpp"
#include "ui/panels/palette_bar.hpp"

// Top-level layout and wiring only. Pinned in memory (no copy/move).
class RootView
{
public:
    explicit RootView(AppState& state)
        : palette_(state), fileZoom_(state), info_(state), canvas_(state)
    {
        root_.style.direction = FlexDirection::Column;
        root_.style.width = Size::full();
        root_.style.height = Size::full();
        root_.addChild(palette_.view());
        root_.addChild(fileZoom_.view());
        root_.addChild(info_.view());
        root_.addChild(canvas_.view());
    }
    RootView(const RootView&) = delete;
    RootView& operator=(const RootView&) = delete;

    View& view() { return root_; }

private:
    PaletteBar palette_;
    FileZoomBar fileZoom_;
    InfoBar info_;
    CanvasPanel canvas_;
    View root_;
};
