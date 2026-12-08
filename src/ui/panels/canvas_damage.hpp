#pragma once
#include <optional>
#include "liteui.hpp"
#include "core/document/changed_region.hpp"
#include "core/document/stroke.hpp"
#include "state/app_state.hpp"
#include "ui/panels/page_geometry.hpp"

// Tells a retained canvas WHAT to repaint. Once per frame (from the damage
// poller) it compares the revisions of the picture, the view and the tools'
// previews with the last time and reports:
//
//   a stroke drawn or extended   its box only (Drawing::takeChanged)
//   a shape preview that moved   the box it left plus the box it now fills
//   anything else                the whole canvas: zoom, pan, resize, undo,
//                                redo, clear, a new page, the drop highlight
//
// Boxes are in document units where they come from and are put on the canvas
// with the same PageGeometry the painter uses. A repaint is only ever too big,
// never too small: when in doubt it reports everything.
class CanvasDamageTracker
{
public:
    explicit CanvasDamageTracker(AppState& state) : state_(state) {}

    // Something this class cannot see changed what the canvas shows.
    void invalidateAll() { full_ = true; }

    // Call from onPaint once the viewport is up to date (setDpr runs there and
    // bumps its revision, which must not cause another paint).
    void painted() { lastViewportRev_ = state_.viewport.revision(); }

    // `preview` is the shape being dragged, or null. UI thread.
    void report(CanvasDamage& damage, const Stroke* preview)
    {
        const unsigned drawRev = state_.drawing.revision();
        const unsigned viewRev = state_.viewport.revision();
        const unsigned previewRev = state_.tools.previewRevision();
        const ChangedRegion changed = state_.drawing.takeChanged(); // always drain it

        const std::optional<Bounds> box =
            preview ? pointsBounds(preview->pts, 0, preview->width / 2.0f) : std::nullopt;
        const bool drawChanged = drawRev != lastDrawingRev_;
        const bool previewMoved = previewRev != lastPreviewRev_ || box.has_value() != previewBox_.has_value();

        const bool full = full_ || viewRev != lastViewportRev_ ||
                          (drawChanged && (!changed.any() || changed.all()));
        DirtyRect rect;
        if (!full)
        {
            const PageGeometry pg = pageGeometry(state_.viewport, state_.drawing);
            if (drawChanged)
                rect = rect.united(onCanvas(pg, changed.bounds()));
            if (previewMoved)
            {
                if (previewBox_)
                    rect = rect.united(onCanvas(pg, *previewBox_));
                if (box)
                    rect = rect.united(onCanvas(pg, *box));
            }
        }

        lastDrawingRev_ = drawRev;
        lastViewportRev_ = viewRev;
        lastPreviewRev_ = previewRev;
        previewBox_ = box;
        full_ = false;

        if (full)
            damage.invalidateAll();
        else if (!rect.empty())
            damage.invalidate(rect);
    }

private:
    // A box in document units on the canvas, with a logical unit to spare on
    // every side for the antialiased edge.
    static DirtyRect onCanvas(const PageGeometry& pg, const Bounds& b)
    {
        constexpr float kFringe = 1.0f;
        return DirtyRect{pg.ox + b.x0 * pg.k - kFringe, pg.oy + b.y0 * pg.k - kFringe,
                         (b.x1 - b.x0) * pg.k + 2 * kFringe, (b.y1 - b.y0) * pg.k + 2 * kFringe};
    }

    AppState& state_;
    bool full_ = true; // the first paint is a full one
    unsigned lastDrawingRev_ = ~0u;
    unsigned lastViewportRev_ = ~0u;
    unsigned lastPreviewRev_ = ~0u;
    std::optional<Bounds> previewBox_; // the preview as it was painted, in document units
};
