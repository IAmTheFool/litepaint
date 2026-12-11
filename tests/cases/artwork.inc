// The document: Artwork, its edits and undo, the Painter, and the changed region
// (core/document/artwork.hpp, painter.hpp, pixel_delta.hpp, changed_region.hpp).

namespace
{
// Paints the pixels of `r` with `c` through a Painter, as one stroke inside the open edit.
void paintRect(Artwork& art, const IRect& r, Rgba8 c, std::uint8_t coverage = 255)
{
    Painter p(art, c);
    p.draw([&](Painter& s)
           {
               for (int y = r.y0; y < r.y1; ++y)
                   for (int x = r.x0; x < r.x1; ++x)
                       s.plot(x, y, coverage);
           });
}

// One edit that paints `r`: begin, paint, commit.
void editRect(Artwork& art, const IRect& r, Rgba8 c = Rgba8{0, 0, 0, 255})
{
    art.beginEdit();
    paintRect(art, r, c);
    art.commitEdit();
}
} // namespace

// ---- a new artwork ----

TEST_CASE("Artwork starts as a white default page with nothing to undo", "[artwork]")
{
    const Artwork a;
    REQUIRE(a.width() == 816);
    REQUIRE(a.height() == 1056);
    REQUIRE(a.bitmap().width() == 816);
    REQUIRE(a.bitmap().at(0, 0) == kPageColor);
    REQUIRE(a.bitmap().at(815, 1055) == kPageColor);
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE_FALSE(a.canUndo());
    REQUIRE_FALSE(a.canRedo());
    REQUIRE_FALSE(a.editOpen());
    REQUIRE(a.revision() == 0u);
}

TEST_CASE("Artwork clamps its size to 1..8192", "[artwork]")
{
    REQUIRE(Artwork(0, -5).width() == 1);
    REQUIRE(Artwork(0, -5).height() == 1);
    REQUIRE(Artwork(100000, 300).width() == 8192);
    REQUIRE(Artwork(100000, 300).height() == 300);
    Artwork a;
    a.reset(0, 99999);
    REQUIRE(a.width() == 1);
    REQUIRE(a.height() == 8192);
}

TEST_CASE("Artwork owns its history, so it moves but does not copy", "[artwork]")
{
    static_assert(!std::is_copy_constructible_v<Artwork>);
    static_assert(!std::is_copy_assignable_v<Artwork>);
    static_assert(std::is_move_constructible_v<Artwork>);
    static_assert(std::is_move_assignable_v<Artwork>);
    Artwork a(50, 40);
    drawDot(a, 10, 10);
    Artwork b = std::move(a);
    REQUIRE(b.canUndo());
    REQUIRE(b.width() == 50);
}

// ---- edits: one gesture, one undo step ----

TEST_CASE("Artwork: an edit is one undo step, and undo and redo restore the pixels exactly", "[artwork][edit]")
{
    Artwork a(300, 200);
    const Bitmap blank = a.bitmap();
    a.beginEdit();
    REQUIRE(a.editOpen());
    paintRect(a, IRect{10, 10, 20, 20}, Rgba8{255, 0, 0, 255});
    paintRect(a, IRect{150, 120, 160, 130}, Rgba8{0, 255, 0, 255}); // far away: a second square
    a.commitEdit();
    REQUIRE_FALSE(a.editOpen());
    REQUIRE(a.history().undoSteps() == 1);
    const Bitmap drawn = a.bitmap();
    REQUIRE(drawn.at(15, 15) == Rgba8{255, 0, 0, 255});
    REQUIRE(drawn.at(155, 125) == Rgba8{0, 255, 0, 255});

    REQUIRE(a.undo());
    REQUIRE(a.bitmap() == blank);
    REQUIRE(a.canRedo());
    REQUIRE(a.redo());
    REQUIRE(a.bitmap() == drawn);
    REQUIRE_FALSE(a.canRedo());
}

TEST_CASE("Artwork cannot undo or redo while an edit is open", "[artwork][edit]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    REQUIRE(a.canUndo());
    a.beginEdit();
    paintRect(a, IRect{10, 10, 12, 12}, Rgba8{9, 9, 9, 255});
    REQUIRE_FALSE(a.canUndo());
    REQUIRE_FALSE(a.undo());
    a.commitEdit();
    REQUIRE(a.undo());
    REQUIRE(a.canRedo());
    a.beginEdit();
    REQUIRE_FALSE(a.canRedo()); // the edit has not discarded the steps yet, but they cannot be used
    REQUIRE_FALSE(a.redo());
}

TEST_CASE("Artwork: beginEdit commits an edit that is still open", "[artwork][edit]")
{
    Artwork a(100, 100);
    a.beginEdit();
    paintRect(a, IRect{1, 1, 4, 4}, Rgba8{9, 9, 9, 255});
    a.beginEdit();
    REQUIRE(a.history().undoSteps() == 1);
    a.commitEdit();
    REQUIRE(a.history().undoSteps() == 1); // the second edit changed nothing
}

TEST_CASE("Artwork: an edit that changes nothing is not a step and leaves the revision alone", "[artwork][edit]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    a.undo();
    const unsigned rev = a.revision();
    REQUIRE(a.canRedo());

    a.beginEdit();
    a.commitEdit();
    REQUIRE(a.revision() == rev);
    REQUIRE(a.canRedo()); // a click that drew nothing keeps the redo steps

    a.beginEdit();
    paintRect(a, IRect{50, 50, 60, 60}, Rgba8{1, 1, 1, 255});
    a.abortEdit(); // a cancelled drag: the same as an edit that changed nothing
    REQUIRE(a.revision() == rev);
    REQUIRE(a.canRedo());
    REQUIRE(isBlank(a.bitmap()));
}

TEST_CASE("Artwork: painting the color that is already there records no step", "[artwork][edit]")
{
    Artwork a(100, 100);
    a.beginEdit();
    paintRect(a, IRect{1, 1, 30, 30}, kPageColor); // white on white
    a.commitEdit();
    REQUIRE_FALSE(a.canUndo());
    REQUIRE(a.revision() == 0u);
}

TEST_CASE("Artwork: a new step discards the redo steps", "[artwork][edit]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    editRect(a, IRect{10, 10, 14, 14});
    a.undo();
    REQUIRE(a.canRedo());
    editRect(a, IRect{20, 20, 24, 24});
    REQUIRE_FALSE(a.canRedo());
    REQUIRE(a.history().undoSteps() == 2);
}

TEST_CASE("Artwork abortEdit puts every pixel back and records nothing", "[artwork][edit]")
{
    Artwork a(300, 300);
    editRect(a, IRect{5, 5, 10, 10});
    const Bitmap before = a.bitmap();
    const unsigned rev = a.revision();
    a.beginEdit();
    paintRect(a, IRect{0, 0, 300, 300}, Rgba8{200, 0, 0, 255});
    a.abortEdit();
    REQUIRE_FALSE(a.editOpen());
    REQUIRE(a.bitmap() == before);
    REQUIRE(a.revision() == rev);
    REQUIRE(a.history().undoSteps() == 1);
}

TEST_CASE("Artwork undoes a mix of edits in reverse order, back to the start", "[artwork][edit]")
{
    Artwork a(200, 150);
    std::vector<Bitmap> states{a.bitmap()};
    editRect(a, IRect{5, 5, 40, 40}, Rgba8{255, 0, 0, 255});
    states.push_back(a.bitmap());
    editRect(a, IRect{30, 30, 90, 70}, Rgba8{0, 0, 255, 255});
    states.push_back(a.bitmap());
    a.clear();
    states.push_back(a.bitmap());
    editRect(a, IRect{100, 100, 130, 110}, Rgba8{0, 255, 0, 255});
    states.push_back(a.bitmap());
    for (std::size_t i = states.size() - 1; i > 0; --i)
    {
        REQUIRE(a.bitmap() == states[i]);
        REQUIRE(a.undo());
    }
    REQUIRE(a.bitmap() == states[0]);
    REQUIRE_FALSE(a.canUndo());
    for (std::size_t i = 1; i < states.size(); ++i)
    {
        REQUIRE(a.redo());
        REQUIRE(a.bitmap() == states[i]);
    }
}

TEST_CASE("Artwork: random edits, undos and redos always match a model", "[artwork][edit]")
{
    std::mt19937 rng(21);
    auto pick = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    Artwork a(260, 200);
    std::vector<Bitmap> timeline{a.bitmap()}; // the state after each step; `at` is where we are
    std::size_t at = 0;
    for (int n = 0; n < 150; ++n)
    {
        switch (pick(0, 5))
        {
        case 0: // undo
            if (a.undo())
                --at;
            break;
        case 1: // redo
            if (a.redo())
                ++at;
            break;
        case 2: // clear
        {
            const bool wasBlank = isBlank(a.bitmap());
            a.clear();
            if (!wasBlank)
            {
                timeline.resize(at + 1);
                timeline.push_back(a.bitmap());
                ++at;
            }
            break;
        }
        default: // a stroke
        {
            const IRect r{pick(-20, 250), pick(-20, 190), pick(-20, 290), pick(-20, 230)};
            const Rgba8 c{static_cast<std::uint8_t>(pick(0, 255)), static_cast<std::uint8_t>(pick(0, 255)), 0, static_cast<std::uint8_t>(pick(40, 255))};
            const Bitmap before = a.bitmap();
            editRect(a, r, c);
            if (!(a.bitmap() == before))
            {
                timeline.resize(at + 1);
                timeline.push_back(a.bitmap());
                ++at;
            }
            break;
        }
        }
        REQUIRE(a.bitmap() == timeline[at]);
        REQUIRE(a.canUndo() == (at > 0));
        REQUIRE(a.canRedo() == (at + 1 < timeline.size()));
    }
}

TEST_CASE("Artwork keeps working past the history limit", "[artwork][edit]")
{
    Artwork a(64, 64);
    for (int i = 0; i < 70; ++i)
        editRect(a, IRect{i % 60, 5, i % 60 + 3, 8}, Rgba8{static_cast<std::uint8_t>(i), 0, 0, 255});
    REQUIRE(a.history().undoSteps() == History::kMaxSteps);
    int undone = 0;
    while (a.undo())
        ++undone;
    REQUIRE(undone == static_cast<int>(History::kMaxSteps));
    REQUIRE_FALSE(a.canUndo());
}

// ---- memory: only the squares an edit reached are saved ----

TEST_CASE("Artwork saves only the 128 x 128 squares an edit reached, before and after", "[artwork][edit]")
{
    Artwork a(300, 300); // 3 x 3 squares, the last row and column 44 pixels wide
    editRect(a, IRect{290, 290, 295, 295}); // inside the bottom-right square: 44 x 44
    // The page was blank, so the "before" pixels are one color and cost nothing: only the "after" is kept.
    REQUIRE(a.history().undoBytes() == 44uz * 44uz * 4uz);

    Artwork b(300, 300);
    editRect(b, IRect{120, 120, 140, 140}); // straddles the corner of four squares
    REQUIRE(b.history().undoBytes() == 4uz * 128uz * 128uz * 4uz); // four whole squares of "after" pixels
}

TEST_CASE("Artwork keeps both sides of a square when neither is one color", "[artwork][edit]")
{
    Artwork a(300, 300);
    editRect(a, IRect{0, 0, 300, 300}, Rgba8{50, 50, 50, 255});
    a.setBitmap(a.bitmap()); // a fresh history on the gray page ...
    a.beginEdit();
    a.pixels().at(5, 5) = Rgba8{1, 2, 3, 255}; // ... made not uniform
    a.touch(IRect{5, 5, 6, 6});
    a.commitEdit();
    editRect(a, IRect{10, 10, 12, 12}, Rgba8{200, 0, 0, 255}); // over a page with a dot on it
    REQUIRE(a.history().undoBytes() >= 2uz * 128uz * 128uz * 4uz);
}

TEST_CASE("Artwork drops a square from a step when the edit put its pixels back", "[artwork][edit]")
{
    Artwork a(300, 300);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    p.draw([&](Painter& s) { s.plot(10, 10, 255); s.plot(200, 200, 255); });
    p.restore(IRect{150, 150, 300, 300}); // takes the second pixel off again
    a.commitEdit();
    REQUIRE(a.history().undoSteps() == 1);
    REQUIRE(a.history().undoBytes() == 128uz * 128uz * 4uz); // only the first square
}

// ---- Clear ----

TEST_CASE("Artwork clear whitens the page as one undo step, and undo and redo bring it back", "[artwork][clear]")
{
    Artwork a(120, 90);
    editRect(a, IRect{10, 10, 50, 50});
    const Bitmap drawn = a.bitmap();
    a.clear();
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE(a.history().undoSteps() == 2);
    REQUIRE(a.undo());
    REQUIRE(a.bitmap() == drawn);
    REQUIRE(a.redo());
    REQUIRE(isBlank(a.bitmap()));
}

TEST_CASE("Artwork clear saves only the squares that are not blank", "[artwork][clear]")
{
    Artwork a(600, 600); // 5 x 5 squares
    editRect(a, IRect{5, 5, 9, 9});
    a.clear();
    REQUIRE(isBlank(a.bitmap()));
    // the dot's step, then the clear: the clear's before pixels (the dot) are kept, its after (white) is free
    REQUIRE(a.history().undoSteps() == 2);
    REQUIRE(a.history().undoBytes() == 2uz * 128uz * 128uz * 4uz); // the dot step keeps its "after", the clear step its "before"
    a.undo();
    REQUIRE(a.bitmap().at(6, 6) == Rgba8{0, 0, 0, 255});
}

TEST_CASE("Artwork clear on a blank page is not an edit", "[artwork][clear]")
{
    Artwork a(120, 90);
    const unsigned rev = a.revision();
    a.clear();
    REQUIRE_FALSE(a.canUndo());
    REQUIRE(a.revision() == rev);
}

TEST_CASE("Artwork clear in the middle of an edit takes the whole edit with it", "[artwork][clear]")
{
    Artwork a(120, 90);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    p.draw([&](Painter& s) { s.plot(5, 5, 255); });
    a.clear(); // closes the edit, then clears
    REQUIRE_FALSE(a.editOpen());
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE_FALSE(p.alive());
    p.draw([&](Painter& s) { s.plot(6, 6, 255); }); // the tool is still dragging: nothing happens
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE(a.undo()); // one step: the clear
    REQUIRE(a.bitmap().at(5, 5) == Rgba8{0, 0, 0, 255});
    REQUIRE(a.undo()); // and the stroke before it
    REQUIRE(isBlank(a.bitmap()));
}

// ---- revision and the changed region ----

TEST_CASE("Artwork revision changes on every edit, undo and redo", "[artwork][changed]")
{
    Artwork a(100, 100);
    unsigned r = a.revision();
    editRect(a, IRect{1, 1, 5, 5});
    REQUIRE(a.revision() != r);
    r = a.revision();
    a.undo();
    REQUIRE(a.revision() != r);
    r = a.revision();
    a.redo();
    REQUIRE(a.revision() != r);
    r = a.revision();
    a.clear();
    REQUIRE(a.revision() != r);
}

TEST_CASE("Artwork reports nothing changed before any edit", "[artwork][changed]")
{
    Artwork a(100, 100);
    REQUIRE_FALSE(a.takeChanged().any());
}

TEST_CASE("Artwork: a stroke reports a box that holds the pixels it changed", "[artwork][changed]")
{
    Artwork a(300, 300);
    a.beginEdit();
    paintRect(a, IRect{20, 30, 25, 33}, Rgba8{0, 0, 0, 255});
    const ChangedRegion c = a.takeChanged();
    REQUIRE(c.any());
    REQUIRE_FALSE(c.all());
    REQUIRE(c.bounds().intersect(IRect{20, 30, 25, 33}) == IRect{20, 30, 25, 33}); // never too small
    REQUIRE(c.bounds().width() < 40); // and not a whole 128 square
    a.commitEdit();
}

TEST_CASE("Artwork: takeChanged forgets what it returned and merges what came between", "[artwork][changed]")
{
    Artwork a(300, 300);
    a.beginEdit();
    paintRect(a, IRect{10, 10, 12, 12}, Rgba8{0, 0, 0, 255});
    REQUIRE(a.takeChanged().any());
    REQUIRE_FALSE(a.takeChanged().any());
    paintRect(a, IRect{10, 10, 12, 12}, Rgba8{1, 1, 1, 255}); // (a different stroke over the same pixels)
    paintRect(a, IRect{200, 250, 205, 255}, Rgba8{0, 0, 0, 255});
    const ChangedRegion c = a.takeChanged();
    REQUIRE(c.bounds().intersect(IRect{10, 10, 205, 255}) == IRect{10, 10, 205, 255});
    a.commitEdit();
}

TEST_CASE("Artwork: undo and redo report the box of the step, not everything", "[artwork][changed]")
{
    Artwork a(400, 400);
    editRect(a, IRect{300, 300, 310, 310});
    a.takeChanged();
    a.undo();
    ChangedRegion c = a.takeChanged();
    REQUIRE(c.any());
    REQUIRE_FALSE(c.all());
    REQUIRE(c.bounds().intersect(IRect{300, 300, 310, 310}) == IRect{300, 300, 310, 310});
    REQUIRE(c.bounds().x0 >= 256); // only the squares of the step
    a.redo();
    c = a.takeChanged();
    REQUIRE_FALSE(c.all());
    REQUIRE(c.bounds().intersect(IRect{300, 300, 310, 310}) == IRect{300, 300, 310, 310});
}

TEST_CASE("Artwork: a cancelled edit still reports the box it painted over and took back", "[artwork][changed]")
{
    Artwork a(300, 300);
    a.beginEdit();
    paintRect(a, IRect{40, 40, 60, 60}, Rgba8{0, 0, 0, 255});
    a.takeChanged();
    a.abortEdit();
    const ChangedRegion c = a.takeChanged();
    REQUIRE(c.bounds().intersect(IRect{40, 40, 60, 60}) == IRect{40, 40, 60, 60}); // the canvas must show it gone
}

TEST_CASE("Artwork: a new picture reports everything, and a later box does not narrow it", "[artwork][changed]")
{
    Artwork a(100, 100);
    a.reset(50, 50);
    REQUIRE(a.takeChanged().all());
    a.setBitmap(Bitmap(20, 20, Rgba8{1, 2, 3, 255}));
    ChangedRegion c = a.takeChanged();
    REQUIRE(c.all());
    a.setBitmap(Bitmap(20, 20, Rgba8{1, 2, 3, 255}));
    editRect(a, IRect{1, 1, 3, 3});
    REQUIRE(a.takeChanged().all()); // both were never read: still "all"
}

TEST_CASE("ChangedRegion is one box that grows, or everything", "[artwork][changed]")
{
    ChangedRegion c;
    REQUIRE_FALSE(c.any());
    c.add(IRect{});
    REQUIRE_FALSE(c.any()); // an empty box changes nothing
    c.add(IRect{5, 5, 10, 10});
    REQUIRE(c.bounds() == IRect{5, 5, 10, 10});
    c.add(IRect{20, 1, 22, 3});
    REQUIRE(c.bounds() == IRect{5, 1, 22, 10});
    c.addAll();
    REQUIRE(c.all());
    c.add(IRect{0, 0, 1, 1});
    REQUIRE(c.all());
}

// ---- replacing the document ----

TEST_CASE("Artwork reset gives a white page of the new size with no history", "[artwork][replace]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    a.undo();
    a.reset(64, 32);
    REQUIRE(a.width() == 64);
    REQUIRE(a.height() == 32);
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE_FALSE(a.canUndo());
    REQUIRE_FALSE(a.canRedo());
}

TEST_CASE("Artwork setBitmap makes it the picture with a fresh history", "[artwork][replace]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    const unsigned rev = a.revision();
    a.setBitmap(Bitmap(30, 20, Rgba8{7, 8, 9, 255}));
    REQUIRE(a.width() == 30);
    REQUIRE(a.bitmap().at(29, 19) == Rgba8{7, 8, 9, 255});
    REQUIRE_FALSE(a.canUndo());
    REQUIRE(a.revision() != rev);
    // And it can be edited and undone like any other.
    editRect(a, IRect{0, 0, 5, 5});
    REQUIRE(a.undo());
    REQUIRE(a.bitmap() == Bitmap(30, 20, Rgba8{7, 8, 9, 255}));
}

TEST_CASE("Artwork setBitmap refuses an empty bitmap", "[artwork][replace]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    a.setBitmap(Bitmap{});
    REQUIRE(a.width() == 100);
    REQUIRE(a.canUndo());
}

TEST_CASE("Artwork: replacing the picture while an edit is open closes it and stops the painter", "[artwork][replace]")
{
    Artwork a(100, 100);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    p.draw([&](Painter& s) { s.plot(3, 3, 255); });
    a.reset(100, 100);
    REQUIRE_FALSE(a.editOpen());
    REQUIRE_FALSE(p.alive());
    p.draw([&](Painter& s) { s.plot(4, 4, 255); });
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE_FALSE(a.canUndo());
}

TEST_CASE("Artwork snapshot is a copy that later edits do not change", "[artwork][replace]")
{
    Artwork a(100, 100);
    editRect(a, IRect{1, 1, 4, 4});
    const ArtworkSnapshot snap = a.snapshot();
    REQUIRE(snap.revision == a.revision());
    REQUIRE(snap.bitmap == a.bitmap());
    editRect(a, IRect{50, 50, 60, 60});
    REQUIRE_FALSE(snap.bitmap == a.bitmap());
    REQUIRE(snap.bitmap.at(55, 55) == kPageColor);
}

// ---- Painter ----

TEST_CASE("Painter paints opaque color where the coverage is full", "[painter]")
{
    Artwork a(50, 50);
    a.beginEdit();
    paintRect(a, IRect{2, 2, 4, 4}, Rgba8{10, 20, 30, 255});
    REQUIRE(a.bitmap().at(2, 2) == Rgba8{10, 20, 30, 255});
    REQUIRE(a.bitmap().at(3, 3) == Rgba8{10, 20, 30, 255});
    REQUIRE(a.bitmap().at(4, 4) == kPageColor);
    a.commitEdit();
}

TEST_CASE("Painter blends by coverage and by the color's opacity, once", "[painter]")
{
    Artwork a(50, 50);
    a.beginEdit();
    paintRect(a, IRect{0, 0, 1, 1}, Rgba8{0, 0, 0, 255}, 128); // half covered black on white
    REQUIRE(a.bitmap().at(0, 0) == raster::over(kPageColor, Rgba8{0, 0, 0, 128}));
    paintRect(a, IRect{1, 0, 2, 1}, Rgba8{0, 0, 0, 128}, 255); // half opaque black on white
    REQUIRE(a.bitmap().at(1, 0) == raster::over(kPageColor, Rgba8{0, 0, 0, 128}));
    paintRect(a, IRect{2, 0, 3, 1}, Rgba8{0, 0, 0, 255}, 0); // no coverage: nothing
    REQUIRE(a.bitmap().at(2, 0) == kPageColor);
    a.commitEdit();
}

TEST_CASE("Painter: overlaps do not darken a translucent stroke", "[painter]")
{
    Artwork a(50, 50);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 100});
    p.draw([&](Painter& s)
           {
               for (int i = 0; i < 20; ++i)
                   s.plot(7, 7, 255); // the same pixel, twenty times
               s.plot(9, 9, 255);
           });
    REQUIRE(a.bitmap().at(7, 7) == a.bitmap().at(9, 9));
    REQUIRE(a.bitmap().at(7, 7) == raster::over(kPageColor, Rgba8{0, 0, 0, 100}));
    a.commitEdit();
}

TEST_CASE("Painter keeps the largest coverage and paints from the pixel as it was", "[painter]")
{
    Artwork a(50, 50);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    p.draw([&](Painter& s) { s.plot(5, 5, 200); s.plot(5, 5, 80); }); // the lesser one changes nothing
    const Rgba8 high = a.bitmap().at(5, 5);
    REQUIRE(high == raster::over(kPageColor, Rgba8{0, 0, 0, 200}));
    Painter q(a, Rgba8{0, 0, 0, 255});
    q.draw([&](Painter& s) { s.plot(8, 8, 80); s.plot(8, 8, 200); }); // the greater one replaces it, not stacks
    REQUIRE(a.bitmap().at(8, 8) == high);
    a.commitEdit();
}

TEST_CASE("Painter ignores pixels outside the picture", "[painter]")
{
    Artwork a(20, 20);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    p.draw([&](Painter& s)
           {
               s.plot(-1, 5, 255);
               s.plot(5, -1, 255);
               s.plot(20, 5, 255);
               s.plot(5, 20, 255);
               s.plot(100000, -100000, 255);
           });
    a.commitEdit();
    REQUIRE(isBlank(a.bitmap()));
    REQUIRE_FALSE(a.canUndo());
}

TEST_CASE("Painter restore takes its own paint off, and the pixels are as they were", "[painter]")
{
    Artwork a(300, 300);
    editRect(a, IRect{0, 0, 300, 20}, Rgba8{255, 0, 0, 255}); // something already there
    const Bitmap before = a.bitmap();
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 255, 128});
    p.draw([&](Painter& s)
           {
               for (int x = 0; x < 300; ++x)
                   s.plot(x, 10, 255); // over the red
               for (int x = 0; x < 300; ++x)
                   s.plot(x, 100, 255); // over white
           });
    REQUIRE_FALSE(a.bitmap() == before);
    p.restore(IRect{0, 0, 150, 300}); // the left half only
    REQUIRE(a.bitmap().at(50, 10) == before.at(50, 10));
    REQUIRE(a.bitmap().at(50, 100) == before.at(50, 100));
    REQUIRE_FALSE(a.bitmap().at(250, 10) == before.at(250, 10));
    p.restoreAll();
    REQUIRE(a.bitmap() == before);
    REQUIRE(p.painted().empty());
    // After a restore, the same pixels can be painted again from the start.
    p.draw([&](Painter& s) { s.plot(5, 5, 255); });
    REQUIRE(a.bitmap().at(5, 5) == raster::over(before.at(5, 5), Rgba8{0, 0, 255, 128}));
    a.abortEdit();
    REQUIRE(a.bitmap() == before);
}

TEST_CASE("Painter painted() is the box of what it painted", "[painter]")
{
    Artwork a(100, 100);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    REQUIRE(p.painted().empty());
    p.draw([&](Painter& s) { s.plot(10, 20, 255); s.plot(30, 25, 255); });
    REQUIRE(p.painted() == IRect{10, 20, 31, 26});
    a.commitEdit();
}

TEST_CASE("Painter stops when its edit is over", "[painter]")
{
    Artwork a(100, 100);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    REQUIRE(p.alive());
    a.commitEdit();
    REQUIRE_FALSE(p.alive());
    p.draw([&](Painter& s) { s.plot(1, 1, 255); });
    p.restoreAll();
    REQUIRE(isBlank(a.bitmap()));

    a.beginEdit(); // a new edit is a new session: the old painter stays dead
    REQUIRE_FALSE(p.alive());
    p.draw([&](Painter& s) { s.plot(1, 1, 255); });
    a.commitEdit();
    REQUIRE(isBlank(a.bitmap()));
}

TEST_CASE("Painter draw tells the surface what changed, once per call", "[painter]")
{
    Artwork a(100, 100);
    a.beginEdit();
    Painter p(a, Rgba8{0, 0, 0, 255});
    const unsigned r0 = a.revision();
    p.draw([&](Painter& s) { for (int i = 0; i < 30; ++i) s.plot(i, 5, 255); });
    REQUIRE(a.revision() == r0 + 1);
    p.draw([&](Painter&) {}); // nothing painted: nothing to report
    REQUIRE(a.revision() == r0 + 1);
    a.commitEdit();
}

TEST_CASE("Painter works on a plain bitmap, with no history", "[painter]")
{
    Bitmap bm(40, 40, kPageColor);
    PlainSurface surface(bm);
    Painter p(surface, Rgba8{0, 0, 0, 255});
    REQUIRE(p.alive());
    p.draw([&](Painter& s) { s.plot(3, 3, 255); });
    REQUIRE(bm.at(3, 3) == Rgba8{0, 0, 0, 255});
    p.restoreAll();
    REQUIRE(bm.at(3, 3) == kPageColor);
}
