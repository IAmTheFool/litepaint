#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/root_view.hpp"
#include "ui/window_bindings.hpp"

class App
{
public:
    App()
        : rootView_(state_)
        , ui_("Paint", 1000, 700, true) // true: no native title bar, the top bar replaces it
    {
        ui_.setRoot(rootView_.view());
        installWindowBindings(ui_, state_, rootView_.menus(), rootView_.menuState());
    }

    int run()
    {
        ui_.run(); // blocks, pumps the platform event loop
        return 0;
    }

private:
    // Declaration order matters: state first, then the UI that refers to it,
    // then the window that shows the UI.
    AppState state_;
    RootView rootView_;
    LiteUI ui_;
};
