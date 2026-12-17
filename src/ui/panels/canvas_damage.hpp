#pragma once
#include "liteui.hpp"
#include "core/document/changed_region.hpp"
#include "state/app_state.hpp"
#include "state/image_commands.hpp"
#include "ui/panels/canvas_overlay.hpp"
#include "ui/panels/canvas_view_aids.hpp"
#include "ui/panels/page_geometry.hpp"
#include "ui/panels/page_texture.hpp"

// Tells a retained canvas WHAT to repaint, and keeps the page texture in step. Once
// per frame (from the damage poller) it compares the revisions of the picture and the
// view with the last time, copies what changed into the texture, and reports:
//
//   the picture changed, with a box   that box only (Artwork::takeChanged): a stroke,
//                                     an undo of one, a shape being dragged; plus the
//                                     thumbnail panel while it shows (it holds the whole picture)
//   anything else                     the whole canvas: zoom, pan, resize, a new
//                                     picture, a View tab switch, the drop highlight
//
// Boxes are in pixels of the picture and are put on the canvas with the same
// PageGeometry the painter uses. A repaint is only ever too big, never too small:
// when in doubt it reports everything.
class CanvasDamageTracker
{
public:
    CanvasDamageTracker(AppState& state, PageTexture& texture) : state_(state), texture_(texture) {}

    // Something this class cannot see changed what the canvas shows.
    void invalidateAll() { full_ = true; }

    // Call from onPaint once the viewport is up to date (setDpr runs there and
    // bumps its revision, which must not cause another paint).
    void painted() { lastViewportRev_ = state_.viewport.revision(); }

    // What the active tool wants drawn over the picture right now.
    ToolOverlay currentOverlay() const
    {
        ToolOverlay overlay;
        ToolContext ctx = state_.toolContext();
        state_.currentTool().overlay(ctx, overlay);
        addCanvasResizeOverlay(state_, overlay);
        return overlay;
    }

    // UI thread.
    void report(CanvasDamage& damage)
    {
        state_.refreshTool(); // first: it may change pixels, which are read below
        const unsigned drawRev = state_.artwork.revision();
        const unsigned viewRev = state_.viewport.revision();
        const unsigned optionsRev = state_.viewOptions.revision();
        const ChangedRegion changed = state_.artwork.takeChanged(); // always drain it
        texture_.sync(state_.artwork, changed); // before anything is painted from it

        const bool drawChanged = drawRev != lastArtworkRev_;
        const bool full = full_ || viewRev != lastViewportRev_ || optionsRev != lastOptionsRev_ ||
                          (drawChanged && (!changed.any() || changed.all()));
        DirtyRect rect;
        if (!full && drawChanged)
        {
            rect = onCanvas(pageGeometry(state_.viewport, state_.artwork), changed.bounds());
            if (state_.viewOptions.thumbnail()) // the thumbnail shows the whole picture
                rect = rect.united(navigatorDamage(state_.viewport));
        }

        // The overlay (handles, dashed box) is not in the picture: when it changed, the
        // part of the canvas it was in and the part it is in now are stale.
        const ToolOverlay overlay = currentOverlay();
        const bool overlayChanged = !(overlay == lastOverlay_);
        if (!full && overlayChanged)
        {
            const PageGeometry pg = pageGeometry(state_.viewport, state_.artwork);
            rect = rect.united(overlayDamage(pg, lastOverlay_)).united(overlayDamage(pg, overlay));
        }
        lastOverlay_ = overlay;

        lastArtworkRev_ = drawRev;
        lastViewportRev_ = viewRev;
        lastOptionsRev_ = optionsRev;
        full_ = false;

        if (full)
            damage.invalidateAll();
        else if (!rect.empty())
            damage.invalidate(rect);
    }

private:
    // A box of pixels on the canvas, with a logical unit to spare on every side for
    // the filtered edge when zoomed out.
    static DirtyRect onCanvas(const PageGeometry& pg, const IRect& b)
    {
        constexpr float kFringe = 1.0f;
        return DirtyRect{pg.ox + static_cast<float>(b.x0) * pg.k - kFringe, pg.oy + static_cast<float>(b.y0) * pg.k - kFringe,
                         static_cast<float>(b.width()) * pg.k + 2 * kFringe, static_cast<float>(b.height()) * pg.k + 2 * kFringe};
    }

    AppState& state_;
    PageTexture& texture_;
    bool full_ = true; // the first paint is a full one
    unsigned lastArtworkRev_ = ~0u;
    unsigned lastViewportRev_ = ~0u;
    unsigned lastOptionsRev_ = ~0u;
    ToolOverlay lastOverlay_; // what was drawn over the picture last frame
};
