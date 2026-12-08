#pragma once
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include "liteui.hpp"

// Turns "has this canvas's picture gone stale?" checks into CanvasDamage.
//
// A canvas used to say so through View::canvasDirtySource, which LiteUI polled.
// A CanvasDamage is pushed instead: nothing repaints until someone calls
// invalidate() / invalidateAll() on it. Most of this app's canvases (slider,
// brush preview, color button, canvas panel) read state that has no place to
// push from (a getter, a revision number), so they still need a check that runs
// once per frame. This class is that one place.
//
//   v.canvasDamage = damage.watch([&] { return somethingChanged(); });
//
// `changed` runs once per frame, before LiteUI reads any source (it is the poll
// handler's job, see LiteUI::setPollHandler), and a true result calls
// invalidateAll() on the damage it returned. Anything that does know what
// changed and where (a stroke, a worker tile) skips the check and invalidates
// the returned damage itself, which is what a retained canvas will do.
//
// Watches live as long as the poller. It must outlive the LiteUI it polls for
// and the views that hold the damage.
class DamagePoller
{
public:
    // Registers `changed` and returns the damage to assign to View::canvasDamage.
    // `changed` may have side effects and may return false every time: it is then
    // just a per-frame hook (the new-document dialog's probe).
    std::shared_ptr<CanvasDamage> watch(std::function<bool()> changed)
    {
        auto damage = std::make_shared<CanvasDamage>();
        // Everything here is invalidated on the UI thread, inside the poll pass,
        // so a wake would only schedule one more pass. An own (empty) notify also
        // stops LiteUI from installing its wake on this damage.
        damage->setNotify([] {});
        watches_.push_back({std::move(changed), nullptr, damage});
        return damage;
    }

    // Like watch(), for a canvas that knows WHERE it changed (a retained one):
    // `report` runs once per frame and invalidates the damage it is given, the
    // whole canvas or just a rectangle, or does nothing.
    std::shared_ptr<CanvasDamage> track(std::function<void(CanvasDamage&)> report)
    {
        auto damage = std::make_shared<CanvasDamage>();
        damage->setNotify([] {}); // see watch()
        watches_.push_back({nullptr, std::move(report), damage});
        return damage;
    }

    // Runs every check. UI thread only. Wire it with ui.setPollHandler.
    void poll()
    {
        for (auto& w : watches_)
        {
            if (w.report)
                w.report(*w.damage);
            else if (w.changed() && w.damage)
                w.damage->invalidateAll();
        }
    }

private:
    struct Watch
    {
        std::function<bool()> changed;                 // watch()
        std::function<void(CanvasDamage&)> report;     // track()
        std::shared_ptr<CanvasDamage> damage;
    };
    std::vector<Watch> watches_;
};
