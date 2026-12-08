#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/damage_poller.hpp"
#include "ui/root_view.hpp"
#include "ui/window_bindings.hpp"
#include "workers/worker_pool.hpp"

class App
{
public:
    App()
        : rootView_(state_, damage_)
        , ui_("Paint", 1000, 700, true) // true: no native title bar, the top bar replaces it
    {
        // The canvases' "is my picture stale?" checks run here, once per frame,
        // before LiteUI reads any source, and turn a change into damage.
        ui_.setPollHandler([this] { damage_.poll(); });
        ui_.setRoot(rootView_.view());
        installWindowBindings(ui_, state_, rootView_.menus(), rootView_.menuState());

        // Background jobs (file save and open). A worker thread finishes a job and
        // calls wake(), the one liteui call that is safe off the UI thread; the
        // UI thread then runs the finished jobs' completions here, before the
        // repaint, and only here: the state is never touched from a worker.
        state_.background.usePool(&workers_);
        workers_.setNotify([this] { ui_.wake(); });
        ui_.setWakeHandler(
            [this]
            {
                if (state_.background.pump() > 0)
                    ui_.requestRepaint(); // a completion may have closed a dialog or changed the title
            });
    }

    int run()
    {
        ui_.run(); // blocks, pumps the platform event loop
        return 0;
    }

private:
    // Declaration order matters, because members are destroyed in reverse: state
    // first, then the UI that refers to it, then the window that shows the UI,
    // and the worker pool LAST, so it is joined FIRST. liteui requires every
    // thread that can call wake() to be gone before the window is destroyed, and
    // a running job (a save) is allowed to finish before the app exits.
    AppState state_;
    DamagePoller damage_; // before rootView_ and ui_: both use it, and it is destroyed after them
    RootView rootView_;
    LiteUI ui_;
    workers::WorkerPool workers_{1}; // one thread: file jobs run one after the other
};
