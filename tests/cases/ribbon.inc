// What the ribbon, the Edit Colors dialog, the popups and the status bar are built
// on, none of which needs a window: HSL, the palettes, the color editor, the popup
// state, the zoom slider and the status texts.

TEST_CASE("toHsl on the primaries and grays", "[hsl][color]")
{
    REQUIRE(toHsl(Rgba8{255, 0, 0, 255}) == Hsl{0, 100, 50});
    REQUIRE(toHsl(Rgba8{0, 255, 0, 255}) == Hsl{120, 100, 50});
    REQUIRE(toHsl(Rgba8{0, 0, 255, 255}) == Hsl{240, 100, 50});
    REQUIRE(toHsl(Rgba8{255, 255, 255, 255}) == Hsl{0, 0, 100});
    REQUIRE(toHsl(Rgba8{0, 0, 0, 255}) == Hsl{0, 0, 0});
    REQUIRE(toHsl(Rgba8{128, 128, 128, 255}).s == 0);
}

TEST_CASE("fromHsl on known values and with wrapping and clamping", "[hsl][color]")
{
    REQUIRE(fromHsl(Hsl{0, 100, 50}) == Rgba8{255, 0, 0, 255});
    REQUIRE(fromHsl(Hsl{120, 100, 50}) == Rgba8{0, 255, 0, 255});
    REQUIRE(fromHsl(Hsl{240, 100, 50}) == Rgba8{0, 0, 255, 255});
    REQUIRE(fromHsl(Hsl{60, 100, 50}) == Rgba8{255, 255, 0, 255});
    REQUIRE(fromHsl(Hsl{0, 0, 100}) == Rgba8{255, 255, 255, 255});
    REQUIRE(fromHsl(Hsl{0, 50, 0}) == Rgba8{0, 0, 0, 255});
    REQUIRE(fromHsl(Hsl{360, 100, 50}) == fromHsl(Hsl{0, 100, 50}));
    REQUIRE(fromHsl(Hsl{-120, 100, 50}) == fromHsl(Hsl{240, 100, 50}));
    REQUIRE(fromHsl(Hsl{10, 500, 50}) == fromHsl(Hsl{10, 100, 50}));
}

TEST_CASE("HSL round trip stays within one step for every gray and a sweep of colors", "[hsl][color]")
{
    for (int v = 0; v < 256; ++v)
    {
        const Rgba8 g{static_cast<uint8_t>(v), static_cast<uint8_t>(v), static_cast<uint8_t>(v), 255};
        const Rgba8 back = fromHsl(toHsl(g));
        REQUIRE(std::abs(static_cast<int>(back.r) - v) <= 2); // lightness has only 101 steps
        REQUIRE(back.r == back.g);
        REQUIRE(back.g == back.b);
    }
    for (int r = 0; r < 256; r += 51)
        for (int g = 0; g < 256; g += 51)
            for (int b = 0; b < 256; b += 51)
            {
                const Rgba8 c{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255};
                const Rgba8 back = fromHsl(toHsl(c));
                REQUIRE(std::abs(static_cast<int>(back.r) - r) <= 6);
                REQUIRE(std::abs(static_cast<int>(back.g) - g) <= 6);
                REQUIRE(std::abs(static_cast<int>(back.b) - b) <= 6);
            }
}

TEST_CASE("ColorEditor starts from a color and sets channels, clamped", "[hsl][editor]")
{
    ColorEditor e;
    e.begin(Rgba8{10, 20, 30, 255});
    REQUIRE(e.color() == Rgba8{10, 20, 30, 255});
    e.setChannel(0, 200);
    e.setChannel(1, 300); // clamped to 255
    e.setChannel(2, -5);  // clamped to 0
    REQUIRE(e.color() == Rgba8{200, 255, 0, 255});
    e.setChannel(7, 99); // not a channel: nothing happens
    REQUIRE(e.color() == Rgba8{200, 255, 0, 255});
}

TEST_CASE("ColorEditor revision moves only when the color changes", "[hsl][editor]")
{
    ColorEditor e;
    e.begin(Rgba8{10, 20, 30, 255});
    const unsigned r = e.revision();
    e.begin(Rgba8{10, 20, 30, 255});
    e.setChannel(0, 10);
    REQUIRE(e.revision() == r);
    e.setChannel(0, 11);
    REQUIRE(e.revision() != r);
}

TEST_CASE("ColorEditor setHsl and hsl agree, and a gray keeps the typed hue", "[hsl][editor]")
{
    ColorEditor e;
    e.begin(Rgba8{255, 0, 0, 255});
    REQUIRE(e.hsl() == Hsl{0, 100, 50});
    e.setHsl(Hsl{120, 100, 50});
    REQUIRE(e.color() == Rgba8{0, 255, 0, 255});
    e.setHsl(Hsl{200, 0, 40}); // a gray: the hue has no color, but it is remembered
    REQUIRE(e.hsl().s == 0);
    REQUIRE(e.hsl().h == 200);
    e.setHsl(Hsl{200, 60, 40}); // saturation back up: still hue 200, not red
    REQUIRE(e.hsl().h == 200);
    e.setHsl(Hsl{-90, 100, 50}); // wraps
    REQUIRE(e.hsl().h == 270);
}

TEST_CASE("The default palette is two rows of ten, and the basic colors fill 8 by 6", "[palette][color]")
{
    REQUIRE(kPaintPalette.size() == 20);
    REQUIRE(kBasicColors.size() == 48);
    for (const Rgba8& c : kPaintPalette)
        REQUIRE(c.a == 255);
    for (const Rgba8& c : kBasicColors)
        REQUIRE(c.a == 255);
    REQUIRE(kPaintPalette[0] == Rgba8{0, 0, 0, 255});
    REQUIRE(kPaintPalette[10] == Rgba8{255, 255, 255, 255});
}

TEST_CASE("CustomColors fills the slots in order and then reuses the oldest", "[palette][color]")
{
    CustomColors c;
    REQUIRE(c.count() == 0);
    REQUIRE_FALSE(c.slot(0).has_value());
    REQUIRE(c.add(Rgba8{1, 1, 1, 255}) == 0);
    REQUIRE(c.add(Rgba8{2, 2, 2, 255}) == 1);
    REQUIRE(c.count() == 2);
    REQUIRE(c.slot(1).value_or(Rgba8{}) == Rgba8{2, 2, 2, 255});
    for (std::size_t i = 2; i < CustomColors::kSlots; ++i)
        c.add(Rgba8{static_cast<uint8_t>(i + 1), 0, 0, 255});
    REQUIRE(c.count() == CustomColors::kSlots);
    REQUIRE(c.add(Rgba8{9, 9, 9, 255}) == 0); // wrapped: the oldest goes
    REQUIRE(c.slot(0).value_or(Rgba8{}) == Rgba8{9, 9, 9, 255});
    REQUIRE(c.count() == CustomColors::kSlots);
    REQUIRE_FALSE(c.slot(CustomColors::kSlots).has_value()); // out of range
    REQUIRE(CustomColors::kRibbonShown <= CustomColors::kSlots);
}

TEST_CASE("ColorState starts with Color 1 selected", "[colors]")
{
    ColorState c;
    REQUIRE(c.active == ColorSlot::Primary);
    c.get(c.active) = Rgba8{5, 6, 7, 255};
    REQUIRE(c.color1 == Rgba8{5, 6, 7, 255});
    c.active = ColorSlot::Secondary;
    c.get(c.active) = Rgba8{8, 9, 10, 255};
    REQUIRE(c.color2 == Rgba8{8, 9, 10, 255});
    REQUIRE(c.color1 == Rgba8{5, 6, 7, 255});
}

TEST_CASE("The generic popup opens at a place, replaces another, and closes", "[popup][overlays]")
{
    UiState u;
    REQUIRE(u.popup().id == PopupId::None);
    u.openPopup(PopupId::Size, 12.0f, 34.0f);
    REQUIRE(u.overlays().isOpen(Overlay::Popup));
    REQUIRE(u.popup().id == PopupId::Size);
    REQUIRE(u.popup().x == 12.0f);
    REQUIRE(u.popup().y == 34.0f);
    u.openPopup(PopupId::Shapes, 1.0f, 2.0f); // replaces
    REQUIRE(u.popup().id == PopupId::Shapes);
    REQUIRE(u.overlays().openings(Overlay::Popup) == 2);
    u.closeOverlay(Overlay::Popup);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::Popup));
    REQUIRE(u.popup().id == PopupId::None);
    u.openPopup(PopupId::None, 0, 0); // closes, never opens
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::Popup));
}

TEST_CASE("The generic popup cannot be opened without saying which", "[popup][overlays]")
{
    UiState u;
    u.openOverlay(Overlay::Popup);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::Popup));
}

TEST_CASE("Escape closes the popup", "[popup][overlays]")
{
    AppState s;
    s.openPopup(PopupId::Size, 0, 0);
    REQUIRE(s.dismissTopOverlay());
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::Popup));
    REQUIRE(s.popup().id == PopupId::None);
}

TEST_CASE("A context menu runs an enabled row, closing first", "[popup][overlays]")
{
    UiState u;
    int ran = 0;
    bool wasOpenInAction = true;
    std::vector<ContextItem> items;
    items.push_back({"Copy", [&] { ++ran; wasOpenInAction = u.overlays().isOpen(Overlay::Popup); }, {}});
    items.push_back({"Paste", [&] { ran += 10; }, [] { return false; }}); // disabled
    u.openContextMenu(std::move(items), 5.0f, 6.0f);
    REQUIRE(u.popup().id == PopupId::Context);
    REQUIRE(u.popup().items.size() == 2);

    u.runContextItem(1); // disabled: nothing, the menu stays
    REQUIRE(ran == 0);
    REQUIRE(u.overlays().isOpen(Overlay::Popup));
    u.runContextItem(9); // out of range
    REQUIRE(ran == 0);

    u.runContextItem(0);
    REQUIRE(ran == 1);
    REQUIRE_FALSE(wasOpenInAction); // closed before the action ran
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::Popup));
}

TEST_CASE("A context menu keeps at most kMaxItems rows and an empty one does not open", "[popup][overlays]")
{
    UiState u;
    u.openContextMenu({}, 0, 0);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::Popup));
    std::vector<ContextItem> many(PopupState::kMaxItems + 5, ContextItem{"x", {}, {}});
    u.openContextMenu(std::move(many), 0, 0);
    REQUIRE(u.popup().items.size() == PopupState::kMaxItems);
}

TEST_CASE("The Edit Colors dialog opens for a slot and counts as a dialog", "[popup][overlays][colors]")
{
    UiState u;
    REQUIRE(u.editSlot() == ColorSlot::Primary);
    u.openEditColors(ColorSlot::Secondary);
    REQUIRE(u.editSlot() == ColorSlot::Secondary);
    REQUIRE(u.overlays().isOpen(Overlay::EditColors));
    REQUIRE(u.overlays().dialogOpen());
}

TEST_CASE("The ribbon starts on the Home tab; no selection until a tool sets one", "[ribbon][app]")
{
    AppState s;
    REQUIRE(s.ribbonTab == 0);
    REQUIRE_FALSE(s.selectionSize.has_value());
    REQUIRE(selectionText(s).empty());
    s.selectionSize = std::make_pair(120, 80);
    REQUIRE(selectionText(s) == "120 x 80px");
}

TEST_CASE("Zoom slider: the ends are the zoom limits and the scale is logarithmic", "[zoom][viewport]")
{
    REQUIRE(near(sliderToZoom(0.0f), kMinZoom, 1e-4f));
    REQUIRE(near(sliderToZoom(1.0f), kMaxZoom, 1e-3f));
    REQUIRE(sliderToZoom(-1.0f) == sliderToZoom(0.0f)); // clamped
    REQUIRE(sliderToZoom(2.0f) == sliderToZoom(1.0f));
    REQUIRE(near(zoomToSlider(kMinZoom), 0.0f, 1e-5f));
    REQUIRE(near(zoomToSlider(kMaxZoom), 1.0f, 1e-5f));
    REQUIRE(zoomToSlider(0.0001f) == 0.0f); // clamped below the minimum
    REQUIRE(zoomToSlider(1000.0f) == 1.0f);
    // The same travel doubles the zoom anywhere.
    REQUIRE(near(sliderToZoom(0.6f) / sliderToZoom(0.5f), sliderToZoom(0.3f) / sliderToZoom(0.2f), 1e-3f));
    for (int i = 0; i <= 20; ++i)
    {
        const float t = static_cast<float>(i) * 0.05f;
        REQUIRE(near(zoomToSlider(sliderToZoom(t)), t, 1e-4f));
    }
    REQUIRE(zoomToSlider(1.0f) > 0.0f);
    REQUIRE(zoomToSlider(1.0f) < 1.0f);
}

TEST_CASE("Status texts: document, image size", "[status]")
{
    AppState s;
    s.newDocument(640, 480);
    REQUIRE(imageSizeText(s) == "640 x 480px");
    REQUIRE(documentText(s) == s.title);
    drawDot(s.artwork, 5, 5);
    REQUIRE(documentText(s) == "* " + s.title);
}

TEST_CASE("Size presets are the four of Paint's size menu", "[brush]")
{
    REQUIRE(kSizePresets == std::array<float, 4>{1.0f, 3.0f, 5.0f, 8.0f});
}
