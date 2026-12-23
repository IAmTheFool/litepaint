// Overlays: which popups and dialogs are open, which is on top, and what Escape
// and the shortcut gates do about it. The "Save changes?" question (ConfirmSave)
// is open exactly while an action waits, so it is tested through AppState.

namespace
{
// An AppState with unsaved changes, so guard() has to ask.
void makeDirty(AppState& s)
{
    drawDot(s.artwork, 1, 1);
}
} // namespace

TEST_CASE("Overlay order is the priority: later is shown over earlier", "[overlays]")
{
    REQUIRE(Overlay::Popup < Overlay::EditColors);
    REQUIRE(Overlay::EditColors < Overlay::NewDialog);
    REQUIRE(Overlay::NewDialog < Overlay::ConfirmSave);
    REQUIRE(Overlay::Properties < Overlay::About);
    REQUIRE(Overlay::About < Overlay::Recover); // the start-up question is over it
    REQUIRE(Overlay::Properties < Overlay::Recover);
    REQUIRE(Overlay::Recover < Overlay::ConfirmSave); // the question can still open over it
    REQUIRE(Overlay::ConfirmSave < Overlay::SaveOptions); // the options can open over the question that asked for the save
    REQUIRE(kOverlayCount == 10);
}

TEST_CASE("Overlays start with nothing open", "[overlays]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    REQUIRE_FALSE(s.overlays().any());
    REQUIRE_FALSE(s.overlays().dialogOpen());
    REQUIRE_FALSE(s.overlays().top().has_value());
    for (Overlay o : {Overlay::EditColors, Overlay::NewDialog, Overlay::ConfirmSave})
    {
        REQUIRE_FALSE(s.overlays().isOpen(o));
        REQUIRE(s.overlays().openings(o) == 0);
    }
}

TEST_CASE("Overlays open and close independently and count every opening", "[overlays]")
{
    UiState u;
    u.openOverlay(Overlay::EditColors);
    u.openOverlay(Overlay::EditColors); // opening again still counts: the popup repaints
    REQUIRE(u.overlays().isOpen(Overlay::EditColors));
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(u.overlays().openings(Overlay::EditColors) == 2);
    REQUIRE(u.overlays().openings(Overlay::NewDialog) == 0);

    u.openOverlay(Overlay::NewDialog);
    u.closeOverlay(Overlay::EditColors);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::EditColors));
    REQUIRE(u.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(u.overlays().openings(Overlay::EditColors) == 2); // closing does not count
    u.closeOverlay(Overlay::EditColors);                      // closing a closed one is harmless
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::EditColors));
}

TEST_CASE("Overlays: the one with the highest priority is on top", "[overlays]")
{
    UiState u;
    u.openOverlay(Overlay::EditColors);
    REQUIRE(u.overlays().top() == Overlay::EditColors);
    u.openOverlay(Overlay::NewDialog);
    REQUIRE(u.overlays().top() == Overlay::NewDialog);
    u.closeOverlay(Overlay::NewDialog);
    REQUIRE(u.overlays().top() == Overlay::EditColors); // the one underneath shows again
    u.closeOverlay(Overlay::EditColors);
    REQUIRE_FALSE(u.overlays().top().has_value());
}

TEST_CASE("Overlays: a popup alone is not a dialog, the New dialog is", "[overlays]")
{
    UiState u;
    u.openPopup(PopupId::Size, 10.0f, 20.0f);
    REQUIRE(u.overlays().any());
    REQUIRE_FALSE(u.overlays().dialogOpen()); // file shortcuts still work with a popup up
    u.closeOverlay(Overlay::Popup);
    u.openOverlay(Overlay::EditColors);
    REQUIRE(u.overlays().dialogOpen()); // Edit Colors needs an answer, like New
    u.closeOverlay(Overlay::EditColors);
    u.openOverlay(Overlay::NewDialog);
    REQUIRE(u.overlays().dialogOpen());
}

TEST_CASE("Overlays: About is a dialog, Escape closes it, and the question can stack over it", "[overlays]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    s.openOverlay(Overlay::About);
    REQUIRE(s.overlays().isOpen(Overlay::About));
    REQUIRE(s.overlays().dialogOpen()); // the file shortcuts wait, as for Properties
    REQUIRE(s.overlays().top() == Overlay::About);

    // Closing the window with unsaved work while About is up: the question is shown over it.
    makeDirty(s);
    s.guard([] {});
    REQUIRE(s.overlays().top() == Overlay::ConfirmSave);
    REQUIRE(s.dismissTopOverlay()); // Escape answers the question first (Cancel)
    REQUIRE(s.overlays().top() == Overlay::About);
    REQUIRE(s.dismissTopOverlay()); // then closes About
    REQUIRE_FALSE(s.overlays().any());
    REQUIRE_FALSE(s.dismissTopOverlay());
}

TEST_CASE("Overlays: ConfirmSave cannot be opened or closed by hand", "[overlays]")
{
    UiState u;
    u.openOverlay(Overlay::ConfirmSave);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE_FALSE(u.overlays().any());

    AppState s;

    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    s.guard([] {});
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    s.closeOverlay(Overlay::ConfirmSave); // ignored: only the answer closes the question
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE(s.askingToSave());
}

// ---- the "Save changes?" question as an overlay ----

TEST_CASE("AppState: a guarded action that has to ask opens ConfirmSave", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    int ran = 0;
    s.guard([&ran] { ++ran; });
    REQUIRE(ran == 0);
    REQUIRE(s.askingToSave());
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE(s.overlays().top() == Overlay::ConfirmSave);
    REQUIRE(s.overlays().openings(Overlay::ConfirmSave) == 1);
    REQUIRE(s.overlays().dialogOpen());
}

TEST_CASE("AppState: a guarded action with nothing to lose opens no overlay", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    int ran = 0;
    s.guard([&ran] { ++ran; });
    REQUIRE(ran == 1);
    REQUIRE_FALSE(s.overlays().any());
}

TEST_CASE("AppState: proceed and cancelPending close ConfirmSave", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    int ran = 0;
    s.guard([&ran] { ++ran; });
    s.proceed();
    REQUIRE(ran == 1);
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::ConfirmSave));

    s.guard([&ran] { ++ran; });
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    s.cancelPending();
    REQUIRE(ran == 1); // not run
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE_FALSE(s.overlays().any());
}

TEST_CASE("AppState: a newer question replaces the waiting one without reopening", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    int first = 0, second = 0;
    s.guard([&first] { ++first; });
    s.guard([&second] { ++second; });
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE(s.overlays().openings(Overlay::ConfirmSave) == 1); // still the same question on screen
    s.proceed();
    REQUIRE(first == 0);
    REQUIRE(second == 1);
}

TEST_CASE("AppState: an action that asks again keeps ConfirmSave open", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    s.guard([&s] { s.guard([] {}); }); // the answer leads to another question
    s.proceed();
    REQUIRE(s.askingToSave());
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    s.proceed();
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::ConfirmSave));
}

TEST_CASE("AppState: ConfirmSave is open exactly when a question waits", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    const auto agrees = [&s] { return s.askingToSave() == s.overlays().isOpen(Overlay::ConfirmSave); };
    REQUIRE(agrees());
    makeDirty(s);
    for (int step = 0; step < 12; ++step)
    {
        switch (step % 4)
        {
        case 0: s.guard([] {}); break;
        case 1: s.guard([&s] { s.guard([] {}); }); break;
        case 2: s.proceed(); break;
        default: s.cancelPending(); break;
        }
        REQUIRE(agrees());
    }
}

TEST_CASE("AppState: closing the window over the New dialog stacks the question on top", "[overlays][dirty]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    s.openOverlay(Overlay::NewDialog);
    int closed = 0;
    s.guard([&closed] { ++closed; }); // what the window's close request does
    REQUIRE(s.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(s.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE(s.overlays().top() == Overlay::ConfirmSave);
    s.proceed();
    REQUIRE(closed == 1);
    REQUIRE(s.overlays().isOpen(Overlay::NewDialog)); // the dialog is still there underneath
    REQUIRE(s.overlays().top() == Overlay::NewDialog);
}

// ---- Escape ----

TEST_CASE("dismissTopOverlay does nothing when no overlay is open", "[overlays]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    REQUIRE_FALSE(s.dismissTopOverlay());
}

TEST_CASE("dismissTopOverlay closes the color picker", "[overlays]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    s.openOverlay(Overlay::EditColors);
    REQUIRE(s.dismissTopOverlay());
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::EditColors));
    REQUIRE_FALSE(s.dismissTopOverlay());
}

TEST_CASE("dismissTopOverlay closes one overlay at a time, the top first", "[overlays]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    makeDirty(s);
    s.openOverlay(Overlay::EditColors);
    s.openOverlay(Overlay::NewDialog);
    int ran = 0;
    s.guard([&ran] { ++ran; }); // question over the dialog over the picker

    REQUIRE(s.dismissTopOverlay()); // the question counts as Cancel
    REQUIRE(ran == 0);
    REQUIRE_FALSE(s.askingToSave());
    REQUIRE(s.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(s.overlays().isOpen(Overlay::EditColors));

    REQUIRE(s.dismissTopOverlay()); // then the dialog
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(s.overlays().isOpen(Overlay::EditColors));

    REQUIRE(s.dismissTopOverlay()); // then the picker
    REQUIRE_FALSE(s.overlays().any());
    REQUIRE_FALSE(s.dismissTopOverlay());
}
