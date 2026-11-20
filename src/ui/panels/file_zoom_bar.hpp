#pragma once
#include "liteui.hpp"
#include "app/app_state.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/button.hpp"

// Second toolbar: Open / Save / Clear, undo / redo, zoom buttons.
class FileZoomBar
{
public:
    explicit FileZoomBar(AppState& state) : bar_(makeBar(42))
    {
        const Color blue{0, 110, 200}, blueHover{20, 130, 225};
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};

        bar_.addChild(makeButton("Open...", blue, blueHover, [&state]
        {
            // Modal and synchronous, so it is safe to call from a click handler.
            auto path = openFilePicker("Open Painting", {{"LiteUI Paint", "*.litepaint"}});
            if (path) // empty if the user cancelled
                state.openFile(*path);
        }));
        bar_.addChild(makeButton("Save...", blue, blueHover, [&state]
        {
            auto path = saveFilePicker("Save Painting", "untitled.litepaint",
                                       {{"LiteUI Paint", "*.litepaint"}}, "litepaint");
            if (path)
                state.saveFile(*path);
        }));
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
