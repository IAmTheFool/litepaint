// History (core/document/history.hpp) and PixelDeltaCommand (pixel_delta.hpp), and how
// AppState keeps the view in step with undo and redo.

namespace
{
// A command that adds `amount` to a counter, and says how many bytes it holds.
class CountCmd final : public Command
{
public:
    CountCmd(int& counter, int amount, std::size_t bytes = 0) : c_(counter), n_(amount), bytes_(bytes) {}
    IRect apply(Page&) override
    {
        c_ += n_;
        return IRect{0, 0, n_, 1};
    }
    IRect revert(Page&) override
    {
        c_ -= n_;
        return IRect{0, 0, n_, 1};
    }
    std::size_t bytes() const override { return bytes_; }

private:
    int& c_;
    int n_;
    std::size_t bytes_;
};
} // namespace

TEST_CASE("History executes, undoes and redoes in order, and returns the box", "[history]")
{
    int v = 0;
    Page page;
    History h;
    REQUIRE_FALSE(h.canUndo());
    REQUIRE(h.execute(page, std::make_unique<CountCmd>(v, 1)) == IRect{0, 0, 1, 1});
    h.execute(page, std::make_unique<CountCmd>(v, 10));
    h.execute(page, std::make_unique<CountCmd>(v, 100));
    REQUIRE(v == 111);
    REQUIRE(h.undo(page) == IRect{0, 0, 100, 1});
    REQUIRE(v == 11);
    h.undo(page);
    REQUIRE(v == 1);
    REQUIRE(h.canRedo());
    REQUIRE(h.redo(page).has_value());
    REQUIRE(v == 11);
    h.undo(page);
    h.undo(page);
    REQUIRE(v == 0);
    REQUIRE_FALSE(h.undo(page).has_value());
    REQUIRE(v == 0);
}

TEST_CASE("History record adds an edit that is already on the page", "[history]")
{
    int v = 5;
    Page page;
    History h;
    h.record(std::make_unique<CountCmd>(v, 5)); // already applied
    REQUIRE(v == 5);
    h.undo(page);
    REQUIRE(v == 0);
    h.redo(page);
    REQUIRE(v == 5);
}

TEST_CASE("History: a new command discards the redo steps", "[history]")
{
    int v = 0;
    Page page;
    History h;
    h.execute(page, std::make_unique<CountCmd>(v, 1));
    h.execute(page, std::make_unique<CountCmd>(v, 2));
    h.undo(page);
    REQUIRE(h.redoSteps() == 1);
    h.execute(page, std::make_unique<CountCmd>(v, 4));
    REQUIRE(h.redoSteps() == 0);
    REQUIRE_FALSE(h.redo(page).has_value());
    h.undo(page);
    h.undo(page);
    REQUIRE(v == 0);
}

TEST_CASE("History keeps at most kMaxSteps undo steps and drops the oldest", "[history]")
{
    int v = 0;
    Page page;
    History h;
    const int n = static_cast<int>(History::kMaxSteps) + 25;
    for (int i = 0; i < n; ++i)
        h.execute(page, std::make_unique<CountCmd>(v, 1));
    REQUIRE(h.undoSteps() == History::kMaxSteps);
    REQUIRE(History::kMaxSteps == 50);
    while (h.undo(page))
    {
    }
    REQUIRE(v == 25); // the oldest 25 could not be undone
}

TEST_CASE("History counts bytes and drops the oldest steps over the budget", "[history]")
{
    int v = 0;
    Page page;
    History h(1000);
    h.execute(page, std::make_unique<CountCmd>(v, 1, 400));
    h.execute(page, std::make_unique<CountCmd>(v, 10, 400));
    REQUIRE(h.undoBytes() == 800);
    h.execute(page, std::make_unique<CountCmd>(v, 100, 400)); // 1200 > 1000: the oldest goes
    REQUIRE(h.undoSteps() == 2);
    REQUIRE(h.undoBytes() == 800);
    h.undo(page);
    h.undo(page);
    REQUIRE_FALSE(h.undo(page).has_value());
    REQUIRE(v == 1); // the oldest step (+1) is the one that was dropped
}

TEST_CASE("History never drops the newest step, even when it alone is over the budget", "[history]")
{
    int v = 0;
    Page page;
    History h(100);
    h.execute(page, std::make_unique<CountCmd>(v, 1, 50));
    h.execute(page, std::make_unique<CountCmd>(v, 10, 5000));
    REQUIRE(h.undoSteps() == 1); // the small one went, the big one stays
    REQUIRE(h.undoBytes() == 5000);
    REQUIRE(h.undo(page).has_value());
    REQUIRE(v == 1);
}

TEST_CASE("History byte count follows undo and redo", "[history]")
{
    int v = 0;
    Page page;
    History h;
    h.execute(page, std::make_unique<CountCmd>(v, 1, 300));
    h.execute(page, std::make_unique<CountCmd>(v, 1, 200));
    h.undo(page);
    REQUIRE(h.undoBytes() == 300);
    h.redo(page);
    REQUIRE(h.undoBytes() == 500);
    h.undo(page);
    h.undo(page);
    REQUIRE(h.undoBytes() == 0);
    h.reset();
    REQUIRE_FALSE(h.canRedo());
    REQUIRE(h.undoBytes() == 0);
}

TEST_CASE("History starts with a 256 MiB budget and owns its commands", "[history]")
{
    static_assert(!std::is_copy_constructible_v<History>);
    static_assert(std::is_nothrow_move_constructible_v<History>);
    REQUIRE(History().byteBudget() == std::size_t{256} * 1024 * 1024);
}

TEST_CASE("PixelBlock keeps a one-color square as that color, for free", "[history]")
{
    const PixelBlock solid(Bitmap(128, 128, Rgba8{9, 8, 7, 255}));
    REQUIRE(solid.isSolid());
    REQUIRE(solid.bytes() == 0);
    REQUIRE(solid.width() == 128);
    REQUIRE(solid.toBitmap() == Bitmap(128, 128, Rgba8{9, 8, 7, 255}));

    Bitmap mixed(10, 6, Rgba8{1, 1, 1, 255});
    mixed.at(9, 5) = Rgba8{2, 2, 2, 255}; // one different pixel, in the last place
    const PixelBlock block{Bitmap(mixed)};
    REQUIRE_FALSE(block.isSolid());
    REQUIRE(block.bytes() == 10uz * 6uz * 4uz);
    REQUIRE(block.toBitmap() == mixed);

    REQUIRE(PixelBlock{}.width() == 0);
    REQUIRE(PixelBlock{}.bytes() == 0);
}

TEST_CASE("PixelBlock writeTo puts its pixels at a place, solid or not", "[history]")
{
    Bitmap page(30, 30, Rgba8{0, 0, 0, 255});
    PixelBlock(Bitmap(4, 3, Rgba8{5, 5, 5, 255})).writeTo(page, 10, 12);
    REQUIRE(page.at(10, 12) == Rgba8{5, 5, 5, 255});
    REQUIRE(page.at(13, 14) == Rgba8{5, 5, 5, 255});
    REQUIRE(page.at(14, 14) == Rgba8{0, 0, 0, 255});
    Bitmap src(2, 2, Rgba8{7, 7, 7, 255});
    src.at(1, 1) = Rgba8{8, 8, 8, 255};
    PixelBlock(std::move(src)).writeTo(page, 0, 0);
    REQUIRE(page.at(1, 1) == Rgba8{8, 8, 8, 255});
    REQUIRE(page.at(0, 0) == Rgba8{7, 7, 7, 255});
    PixelBlock(Bitmap(5, 5, Rgba8{1, 1, 1, 255})).writeTo(page, 28, 28); // over the corner: clipped
    REQUIRE(page.at(29, 29) == Rgba8{1, 1, 1, 255});
}

TEST_CASE("PixelDeltaCommand applies the after pixels and reverts the before pixels", "[history]")
{
    Page page{Bitmap(40, 40, Rgba8{1, 1, 1, 255})};
    page.bitmap().at(11, 13) = Rgba8{3, 3, 3, 255}; // so the before block is not one color
    const Bitmap start = page.bitmap();
    Bitmap after(4, 3, Rgba8{9, 9, 9, 255});
    after.at(0, 0) = Rgba8{4, 4, 4, 255};
    const IRect rect{10, 12, 14, 15};
    PixelDeltaCommand cmd(std::vector<ChunkDelta>{ChunkDelta{rect, PixelBlock(page.bitmap().extract(rect)), PixelBlock(std::move(after))}});
    REQUIRE(cmd.bytes() == 2uz * 4uz * 3uz * 4uz);

    REQUIRE(cmd.apply(page) == rect);
    REQUIRE(page.bitmap().at(10, 12) == Rgba8{4, 4, 4, 255});
    REQUIRE(page.bitmap().at(12, 13) == Rgba8{9, 9, 9, 255});
    REQUIRE(page.bitmap().at(14, 13) == Rgba8{1, 1, 1, 255});
    REQUIRE(cmd.revert(page) == rect);
    REQUIRE(page.bitmap() == start);
}

TEST_CASE("PixelDeltaCommand with several squares reports the box that holds them all", "[history]")
{
    Page page{Bitmap(300, 300, Rgba8{0, 0, 0, 255})};
    std::vector<ChunkDelta> ds;
    for (const IRect r : {IRect{0, 0, 2, 2}, IRect{200, 250, 202, 252}})
        ds.push_back(ChunkDelta{r, PixelBlock(page.bitmap().extract(r)), PixelBlock(Bitmap(r.width(), r.height(), Rgba8{5, 5, 5, 255}))});
    PixelDeltaCommand cmd(std::move(ds));
    REQUIRE(cmd.bytes() == 0); // both sides of both squares are one color
    REQUIRE(cmd.apply(page) == IRect{0, 0, 202, 252});
    REQUIRE(page.bitmap().at(201, 251) == Rgba8{5, 5, 5, 255});
    REQUIRE(page.bitmap().at(100, 100) == Rgba8{0, 0, 0, 255});
    cmd.revert(page);
    REQUIRE(page.bitmap() == Bitmap(300, 300, Rgba8{0, 0, 0, 255}));
}

// ---- AppState keeps the view in step with undo and redo ----

TEST_CASE("AppState undo and redo say whether they did anything", "[history][app]")
{
    AppState s;
    REQUIRE_FALSE(s.undo());
    REQUIRE_FALSE(s.redo());
    drawDot(s.artwork);
    REQUIRE(s.undo());
    REQUIRE(s.redo());
}

TEST_CASE("AppState: undoing Clear makes the document differ from the saved one again", "[history][app]")
{
    AppState s;
    drawDot(s.artwork);
    s.markSaved();
    REQUIRE_FALSE(s.dirty());
    s.artwork.clear();
    REQUIRE(s.dirty());
    s.undo();
    REQUIRE(s.dirty()); // revisions only grow: it asks once too often, never too rarely
}

TEST_CASE("AppState: Open and New start a fresh history", "[history][app]")
{
    const std::string path = tempPath("paint_test_history_open.png");
    FakeCodec codec;
    AppState a;
    a.ports.useImageCodec(&codec);
    drawDot(a.artwork, 10, 10);
    REQUIRE(a.saveFile(path));

    AppState b;
    b.ports.useImageCodec(&codec);
    drawDot(b.artwork, 40, 40);
    REQUIRE(b.openFile(path));
    REQUIRE_FALSE(b.artwork.canUndo()); // the loaded picture is the starting point, not a step
    REQUIRE_FALSE(b.undo());
    REQUIRE(b.artwork.bitmap() == a.artwork.bitmap());

    b.artwork.clear();
    REQUIRE(b.undo()); // but edits made after opening undo normally
    REQUIRE(b.artwork.bitmap() == a.artwork.bitmap());

    b.newDocument(100, 100);
    REQUIRE_FALSE(b.artwork.canUndo());
    REQUIRE_FALSE(b.artwork.canRedo());
    std::filesystem::remove(path);
}
