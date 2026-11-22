#pragma once
#include "liteui.hpp"
#include "app/app_state.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/file_commands.hpp"
#include "ui/widgets/button.hpp"

// Second toolbar: New / Open / Save / Save As / Clear, undo / redo, zoom buttons.
class FileZoomBar
{
public:
    explicit FileZoomBar(AppState& state) : bar_(makeBar(42))
    {
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};

        bar_.addChild(makeButton("New...", grey, greyHover, [&state] { newCommand(state); }));
        bar_.addChild(makeButton("Open...", blue, blueHover, [&state] { openCommand(state); }));
        bar_.addChild(makeButton("Save", blue, blueHover, [&state] { saveCommand(state); }));
        bar_.addChild(makeButton("Save As...", grey, greyHover, [&state] { saveAsCommand(state); }));
        bar_.addChild(makeButton("Clear", grey, greyHover, [&state] { state.drawing.clear(); }));
        bar_.addChild(makeButton("Undo", grey, greyHover, [&state] { state.drawing.undo(); }));
        bar_.addChild(makeButton("Redo", grey, greyHover, [&state] { state.drawing.redo(); }));
        bar_.addChild(makeButton("Zoom -", grey, greyHover, [&state]
        {
            state.viewport.zoomAboutCenter(state.viewport.zoom() / kButtonZoomStep);
        }));
        bar_.addChild(makeButton("Zoom +", grey, greyHover, [&state]
        {
            state.viewport.zoomAboutCenter(state.viewport.zoom() * kButtonZoomStep);
        }));
        bar_.addChild(makeButton("100%", grey, greyHover, [&state]
        {
            state.viewport.zoomAboutCenter(1.0f);
        }));
        bar_.addChild(makeButton("Fit", grey, greyHover, [&state] { state.viewport.requestFit(); }));
    }
    FileZoomBar(const FileZoomBar&) = delete;
    FileZoomBar& operator=(const FileZoomBar&) = delete;

    View& view() { return bar_; }

private:
    View bar_;
};
