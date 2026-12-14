// The Text tool, its editor and keys, with a fake text engine: every character
// is 10 px wide, every line 20 px high, and lines break by character count.
#include "core/text/text_editor.hpp"
#include "state/selection_commands.hpp"

namespace text_test
{
class FakeShape final : public TextShape
{
public:
    FakeShape(std::string text, float width) : text_(std::move(text))
    {
        const std::size_t perLine = std::max<std::size_t>(1, static_cast<std::size_t>(width / 10));
        std::size_t start = 0;
        for (std::size_t i = 0; i < text_.size(); ++i)
        {
            if (text_[i] == '\n')
            {
                lines_.push_back({start, i});
                start = i + 1;
            }
            else if (i - start == perLine)
            {
                lines_.push_back({start, i});
                start = i;
            }
        }
        lines_.push_back({start, text_.size()});
    }
    float height() const override { return 20.0f * static_cast<float>(lines_.size()); }
    TextArea caret(TextPos p) const override
    {
        const std::size_t l = lineOf(p);
        return {10.0f * static_cast<float>(p.index - lines_[l].first), 20.0f * static_cast<float>(l), 1, 20};
    }
    TextPos hit(float x, float y) const override
    {
        const auto l = static_cast<std::size_t>(std::clamp(y / 20.0f, 0.0f, static_cast<float>(lines_.size() - 1)));
        const auto col = static_cast<std::size_t>(std::max(0.0f, std::round(x / 10.0f)));
        return {std::min(lines_[l].first + col, lines_[l].second), false};
    }
    std::vector<TextArea> selection(std::size_t a, std::size_t b) const override
    {
        if (a == b)
            return {};
        return {TextArea{0, 0, 10.0f * static_cast<float>(b - a), 20}};
    }
    TextPos next(TextPos p) const override { return {std::min(p.index + 1, text_.size()), false}; }
    TextPos previous(TextPos p) const override { return {p.index > 0 ? p.index - 1 : 0, false}; }
    TextPos nextWord(TextPos p) const override
    {
        std::size_t i = text_.find(' ', p.index);
        return {i == std::string::npos ? text_.size() : i + 1, false};
    }
    TextPos previousWord(TextPos p) const override
    {
        const std::size_t i = p.index < 2 ? std::string::npos : text_.rfind(' ', p.index - 2);
        return {i == std::string::npos ? 0 : i + 1, false};
    }
    TextPos lineHome(TextPos p) const override { return {lines_[lineOf(p)].first, false}; }
    TextPos lineEnd(TextPos p) const override { return {lines_[lineOf(p)].second, false}; }
    TextPos moveLines(TextPos p, int delta, float x) const override
    {
        const long long l = static_cast<long long>(lineOf(p)) + delta;
        if (l < 0)
            return {0, false};
        if (l >= static_cast<long long>(lines_.size()))
            return {text_.size(), false};
        return hit(x, 20.0f * static_cast<float>(l) + 10);
    }
    // One 8 x 16 block per character.
    TextPixels render(Rgba8 c) const override
    {
        TextPixels out;
        int w = 0;
        for (const auto& line : lines_)
            w = std::max(w, static_cast<int>(line.second - line.first) * 10);
        if (w == 0)
            return out;
        const int h = static_cast<int>(lines_.size()) * 20;
        out.image.width = w;
        out.image.height = h;
        out.image.rgba.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4, 0);
        for (std::size_t l = 0; l < lines_.size(); ++l)
            for (std::size_t i = lines_[l].first; i < lines_[l].second; ++i)
                for (int y = 2; y < 18; ++y)
                    for (int x = 1; x < 9; ++x)
                    {
                        const std::size_t px = (l * 20 + static_cast<std::size_t>(y)) * static_cast<std::size_t>(w) +
                                               (i - lines_[l].first) * 10 + static_cast<std::size_t>(x);
                        out.image.rgba[px * 4] = c.r;
                        out.image.rgba[px * 4 + 1] = c.g;
                        out.image.rgba[px * 4 + 2] = c.b;
                        out.image.rgba[px * 4 + 3] = c.a;
                    }
        return out;
    }

private:
    std::size_t lineOf(TextPos p) const
    {
        std::size_t l = 0;
        while (l + 1 < lines_.size() && lines_[l + 1].first <= p.index)
            ++l;
        return l;
    }
    std::string text_;
    std::vector<std::pair<std::size_t, std::size_t>> lines_;
};

class FakeEngine final : public TextEngine
{
public:
    std::unique_ptr<TextShape> shape(const std::string& t, const TextOptions&, float width) override
    {
        return std::make_unique<FakeShape>(t, width);
    }
};

class FakeClipboard final : public ClipboardPort
{
public:
    bool hasImage() override { return false; }
    std::optional<RasterImage> getImage() override { return std::nullopt; }
    ClipboardStore setImage(const RasterImage&) override { return ClipboardStore::Failed; }
    std::string getText() override { return text; }
    void setText(const std::string& s) override { text = s; }
    std::string text;
};

struct Fixture
{
    FakeEngine engine;
    FakeClipboard clip;
    AppState state;
    Fixture()
    {
        state.ports.useTextEngine(&engine);
        state.ports.useClipboard(&clip);
        state.newDocument(200, 100);
        state.colors.get(ColorSlot::Primary) = Rgba8{255, 0, 0, 255};
        state.colors.get(ColorSlot::Secondary) = Rgba8{0, 0, 255, 255};
        state.selectTool(ToolId::Text);
    }
    TextTool& tool() { return dynamic_cast<TextTool&>(state.currentTool()); }
    void drag(Point a, Point b)
    {
        ToolContext ctx = state.toolContext();
        tool().pointerDown(ctx, a, {});
        tool().pointerMove(ctx, b, {});
        tool().pointerUp(ctx, b, {});
        state.applyToolRequests();
    }
    void key(TextKey k, bool shift = false, bool ctrl = false) { state.textKey(TextKeyEvent{k, shift, ctrl}); }
    Rgba8 at(int x, int y) { return state.artwork.bitmap().at(x, y); }
    bool white()
    {
        for (int y = 0; y < state.artwork.height(); ++y)
            for (int x = 0; x < state.artwork.width(); ++x)
                if (!(at(x, y) == Rgba8{255, 255, 255, 255}))
                    return false;
        return true;
    }
};
} // namespace text_test

TEST_CASE("text editor: typing is one undo step, a selection is replaced", "[text]")
{
    TextEditor e;
    for (const char* c : {"a", "b", "c"})
        e.insert(c, true);
    REQUIRE(e.text() == "abc");
    REQUIRE(e.undo());
    REQUIRE(e.text().empty());
    REQUIRE(e.redo());
    REQUIRE(e.text() == "abc");
    e.select(0, 2);
    e.insert("x\r\ny\x01", false); // CR and control characters are dropped
    REQUIRE(e.text() == "x\nyc");
    REQUIRE(e.undo());
    REQUIRE(e.text() == "abc");
    REQUIRE(e.selected() == "ab");
}

TEST_CASE("text tool: a box, typing and a commit make one undo step", "[text]")
{
    text_test::Fixture f;
    REQUIRE(f.state.ribbonTab == AppState::kTextTab);
    f.drag({10, 10}, {110, 40});
    REQUIRE(f.state.editingText());
    REQUIRE(f.white()); // an empty box changes nothing
    f.state.textInput("Hi");
    REQUIRE(f.at(12, 14) == Rgba8{255, 0, 0, 255}); // the preview is on the picture
    REQUIRE_FALSE(f.state.artwork.canUndo());        // but not yet a step
    f.drag({150, 80}, {150, 80});                    // a click outside keeps it
    REQUIRE_FALSE(f.state.editingText());
    REQUIRE(f.at(12, 14) == Rgba8{255, 0, 0, 255});
    REQUIRE(f.state.artwork.history().canUndo());
    REQUIRE(f.state.undo());
    REQUIRE(f.white());
    REQUIRE_FALSE(f.state.artwork.canUndo());
}

TEST_CASE("text tool: switching tools keeps the text and leaves the Text tab", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {110, 40});
    f.state.textInput("A");
    f.state.selectTool(ToolId::Pen);
    REQUIRE(f.state.ribbonTab == 0);
    REQUIRE(f.at(12, 14) == Rgba8{255, 0, 0, 255});
    REQUIRE(f.state.artwork.canUndo());
}

TEST_CASE("text tool: Escape asks once, then discards", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {110, 40});
    f.state.textInput("A");
    REQUIRE(f.state.toolKey(ToolKeyEvent{ToolKey::Escape, PointerMods{}}));
    REQUIRE(f.state.editingText());
    REQUIRE(f.state.toolKey(ToolKeyEvent{ToolKey::Escape, PointerMods{}}));
    REQUIRE_FALSE(f.state.editingText());
    REQUIRE(f.white());
    REQUIRE_FALSE(f.state.artwork.canUndo());
}

TEST_CASE("text tool: keys edit the text, Undo undoes typing", "[text]")
{
    text_test::Fixture f;
    f.drag({0, 0}, {100, 40});
    f.state.textInput("one two");
    f.key(TextKey::Backspace, false, true);
    REQUIRE(f.tool().editor().text() == "one ");
    REQUIRE(f.state.undo()); // the menu's Undo
    REQUIRE(f.tool().editor().text() == "one two");
    f.key(TextKey::Home);
    f.key(TextKey::Right, true);
    f.key(TextKey::Right, true);
    f.key(TextKey::Cut);
    REQUIRE(f.clip.text == "on");
    f.key(TextKey::End);
    f.key(TextKey::Enter);
    f.key(TextKey::Paste);
    REQUIRE(f.tool().editor().text() == "e two\non");
    f.key(TextKey::Up);
    REQUIRE(f.tool().editor().caret().index == 2);
    f.key(TextKey::SelectAll);
    f.key(TextKey::Delete);
    REQUIRE(f.tool().editor().text().empty());
    REQUIRE(f.white());
}

TEST_CASE("text tool: the ribbon's Cut, Copy and Paste act on the text", "[text]")
{
    text_test::Fixture f;
    f.drag({0, 0}, {100, 40});
    f.state.textInput("abc");
    f.key(TextKey::SelectAll);
    cutSelection(f.state);
    REQUIRE(f.clip.text == "abc");
    pasteClipboard(f.state);
    pasteClipboard(f.state);
    REQUIRE(f.tool().editor().text() == "abcabc");
}

TEST_CASE("text tool: style, color and background show at once", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {110, 40});
    f.state.textInput("A");
    REQUIRE(f.at(60, 20) == Rgba8{255, 255, 255, 255});
    f.state.textOptions.opaque = true;
    f.state.colors.get(ColorSlot::Primary) = Rgba8{0, 128, 0, 255};
    f.state.refreshTool();
    REQUIRE(f.at(60, 20) == Rgba8{0, 0, 255, 255}); // Color 2 behind
    REQUIRE(f.at(12, 14) == Rgba8{0, 128, 0, 255});
    f.key(TextKey::Bold);
    REQUIRE(f.state.textOptions.bold);
    f.state.textOptions.opaque = false;
    f.state.refreshTool();
    REQUIRE(f.at(60, 20) == Rgba8{255, 255, 255, 255});
}

TEST_CASE("text tool: the box grows down, and resizing rewraps", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {60, 30}); // 5 characters wide
    f.state.textInput("abcdefgh");
    REQUIRE(f.tool().box() == IRect{10, 10, 60, 50});
    REQUIRE(f.at(12, 34) == Rgba8{255, 0, 0, 255});
    f.drag({60, 30}, {110, 30}); // the right-hand handle
    REQUIRE(f.tool().box().x1 == 110);
    REQUIRE(f.at(12, 34) == Rgba8{255, 255, 255, 255});
    REQUIRE(f.at(62, 14) == Rgba8{255, 0, 0, 255});
    f.drag({113, 22}, {123, 32}); // the border moves it
    REQUIRE(f.tool().box().x0 == 20);
    REQUIRE(f.at(12, 14) == Rgba8{255, 255, 255, 255});
}

TEST_CASE("text tool: a box past the page edge is clipped, a new page drops it", "[text]")
{
    text_test::Fixture f;
    f.drag({180, 90}, {260, 120});
    f.state.textInput("wide text");
    REQUIRE(f.at(182, 94) == Rgba8{255, 0, 0, 255});
    f.state.newDocument(50, 50);
    REQUIRE_FALSE(f.state.editingText());
    REQUIRE(f.white());
}

TEST_CASE("text tool: a click without a drag makes no box", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {11, 11});
    REQUIRE_FALSE(f.state.editingText());
}

TEST_CASE("text tool: composing text shows but is not typed until committed", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {110, 40});
    f.state.textInput("a");
    f.state.textPreedit("ni", 2);
    REQUIRE(f.at(22, 14) == Rgba8{255, 0, 0, 255}); // drawn
    REQUIRE(f.tool().editor().text() == "a");        // but not part of the text
    const auto caret = f.tool().textCaret();
    REQUIRE(caret.has_value());
    REQUIRE(caret.value_or(std::pair<Point, Point>{}).first.x == 40);
    f.state.textPreedit("", -1);
    REQUIRE(f.at(22, 14) == Rgba8{255, 255, 255, 255});
    f.state.textPreedit("ni", -1);
    f.state.textInput("N");
    REQUIRE(f.tool().editor().text() == "aN");
    REQUIRE(f.at(32, 14) == Rgba8{255, 255, 255, 255});
    REQUIRE(f.state.undo());
    REQUIRE(f.tool().editor().text().empty());
}

TEST_CASE("text tool: composing replaces the selection; a click keeps what shows", "[text]")
{
    text_test::Fixture f;
    f.drag({10, 10}, {110, 40});
    f.state.textInput("abc");
    f.key(TextKey::SelectAll);
    f.state.textPreedit("x", 1);
    REQUIRE(f.tool().editor().text().empty());
    REQUIRE(f.at(12, 14) == Rgba8{255, 0, 0, 255});
    f.drag({150, 80}, {150, 80});
    REQUIRE(f.at(12, 14) == Rgba8{255, 0, 0, 255});
    REQUIRE(f.state.artwork.canUndo());
}
