#pragma once
#include "state/selection_commands.hpp"
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/autosave.hpp"
#include "state/file_jobs.hpp"
#include "state/recovery_commands.hpp"
#include "state/settings_store.hpp"
#include "ui/damage_poller.hpp"
#include "ui/platform/liteui_clipboard.hpp"
#include "core/image/builtin_formats_codec.hpp"
#include "io/config_folder.hpp"
#include "io/process_id.hpp"
#include "io/recent_files_file.hpp"
#include "io/recovery_folder.hpp"
#include "io/settings_file.hpp"
#include "ui/platform/liteui_image_codec.hpp"
#include "ui/platform/liteui_text_engine.hpp"
#include "ui/root_view.hpp"
#include "ui/window_bindings.hpp"
#include "workers/worker_pool.hpp"

class App
{
public:
    // `openPaths`: the pictures named on the command line (absolute, UTF-8; main.cpp makes them so). The
    // first of them that opens becomes the document, as for a file dropped on the window.
    explicit App(std::vector<std::string> openPaths = {})
        : rootView_(state_, damage_)
        , ui_("Paint", 1000, 700, true) // true: no native title bar, the top bar replaces it
    {
        // Wayland: how the desktop finds the window's icon and its place in "open with". It is the name of
        // packaging/linux/litepaint.desktop without the extension. (Windows: nothing.)
        ui_.setAppId("litepaint");
        // The canvases' "is my picture stale?" checks run here, once per frame,
        // before LiteUI reads any source, and turn a change into damage.
        ui_.setPollHandler([this] { damage_.poll(); });
        ui_.setRoot(rootView_.view());
        // Marching ants: nothing is repainted unless a selection is showing.
        ui_.addInterval(100, [this] {
            tickSelection(state_);
        });
        ui_.addInterval(500, [this] { // the text caret blinks
            if (state_.editingText())
                if (auto* text = dynamic_cast<TextTool*>(&state_.currentTool()))
                    text->blink();
        });
        installWindowBindings(ui_, state_, rootView_.menus(), rootView_.menuState());

        // The platform services core/ cannot reach itself: liteui's PNG/JPEG codecs
        // and clipboard, behind the ports of core/image and core/clipboard. BMP, GIF and TIFF are read
        // and written by LitePaint itself, in front of liteui's codec.
        state_.ports.useImageCodec(&imageCodec_);
        state_.ports.useClipboard(&clipboard_);
        state_.ports.useTextEngine(&textEngine_);

        // What the program remembers between runs (the recent files, the last folder, the custom colors,
        // the wheel and smoothing choices) lives in one settings file in the user's configuration folder
        // (io/settings_file.hpp): read once now, and written when something changed, checked about once
        // a second and again when the window closes (run). A file that cannot be read or written just
        // means the defaults or a forgetful program: it is only a convenience, so errors are not
        // reported. The recent list of earlier versions (recent.txt) is carried over once.
        settings_ = SettingsStore(settingsfile::configFile(), recentfile::configFile());
        settings_.load(state_);
        ui_.addInterval(1000, [this] { settings_.saveIfChanged(state_); });

        // Crash recovery (state/autosave.hpp, state/recovery_commands.hpp): while the picture has unsaved
        // changes a copy of it is kept in the recovery folder, written on the same worker as the file jobs.
        // A copy left behind by a run that did not end normally (and whose program is not still working in
        // another window) is offered right now, before anything else; run() removes this run's own copies
        // on a normal exit. Like the settings, none of it is fatal when it cannot be done.
        autosave_.usePool(&workers_);
        if (const auto& dir = autosave_.folder())
            recoverycmd::offer(state_, recoveryfile::orphans(*dir, unixSeconds(), procid::current(), procid::alive));
        ui_.addInterval(static_cast<int>(AutoSave::kBeatSeconds * 1000), [this] { autosave_.tick(state_, unixSeconds()); });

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

        // "Open with" and `litepaint pic.png`: last, because opening is a background job that needs the
        // worker pool and the wake handler above. The document is empty and unchanged now, so nothing is
        // asked; a failure only puts a notice in the status bar, and the empty page stays. A crash-recovery
        // question (offered above) can be up at the same time: it is modal, and answering Recover
        // afterwards replaces this picture, which was not changed.
        if (!openPaths.empty())
            openDroppedAsync(state_, std::move(openPaths));
    }

    int run()
    {
        ui_.run(); // blocks, pumps the platform event loop
        settings_.saveIfChanged(state_); // what changed since the last check, before the state goes
        autosave_.finish(state_);        // a normal exit: the recovery copies are not needed any more
        return 0;
    }

private:
    // Declaration order matters, because members are destroyed in reverse: state
    // first, then the UI that refers to it, then the window that shows the UI,
    // and the worker pool LAST, so it is joined FIRST. liteui requires every
    // thread that can call wake() to be gone before the window is destroyed, and
    // a running job (a save) is allowed to finish before the app exits. The two port
    // implementations come first, so they outlive the state that points at them.
    LiteuiImageCodec liteuiCodec_; // before state_: the state's ports point at these
    BuiltinFormatsCodec imageCodec_{liteuiCodec_}; // BMP, GIF and TIFF itself, the rest through liteui
    LiteuiClipboard clipboard_;
    LiteuiTextEngine textEngine_;
    AppState state_;
    SettingsStore settings_; // after state_: it only reads and writes the state it is handed
    AutoSave autosave_{configdir::folder(), procid::current(), unixSeconds()}; // likewise; its writes go to workers_
    DamagePoller damage_; // before rootView_ and ui_: both use it, and it is destroyed after them
    RootView rootView_;
    LiteUI ui_;
    workers::WorkerPool workers_{1}; // one thread: file jobs run one after the other
};
