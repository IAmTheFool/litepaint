// Helpers shared by the test files that come after this one (one translation unit).

namespace
{
// The value of an optional that the test has just checked, or a failed test (Catch2 reports
// the exception) when it is empty. clang-tidy cannot tell that REQUIRE(opt.has_value())
// guards the *opt after it, so the accesses go through here, where the check is a plain `if`.
template <class T>
T& must(std::optional<T>& o)
{
    if (!o.has_value())
        throw std::logic_error("the optional is empty");
    return *o;
}

template <class T>
const T& must(const std::optional<T>& o)
{
    if (!o.has_value())
        throw std::logic_error("the optional is empty");
    return *o;
}

// A codec with a trivial format, so no liteui is needed: 'P' (PNG) or 'J' (JPEG), the width and
// height as 4 bytes each (little endian), then the RGBA pixels. Remembers the last JPEG quality.
// The value of an optional a test has already shown to be there, or a failure of that test: it throws (Catch
// reports a std::exception as a failed case) so that clang-tidy's optional-access check can see every use is
// guarded. REQUIRE(opt) is not enough for it: it cannot tell that REQUIRE stops the test.
template <class T>
T& need(std::optional<T>& o)
{
    if (!o)
        throw std::logic_error("an optional the test needs is empty");
    return *o;
}
template <class T>
const T& need(const std::optional<T>& o)
{
    if (!o)
        throw std::logic_error("an optional the test needs is empty");
    return *o;
}
template <class T>
T need(std::optional<T>&& o)
{
    if (!o)
        throw std::logic_error("an optional the test needs is empty");
    return std::move(*o);
}

class FakeCodec final : public ImageCodec
{
public:
    mutable int lastQuality = 0;

    static void put32(std::vector<std::uint8_t>& out, int v)
    {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<std::uint8_t>((static_cast<unsigned>(v) >> (8 * i)) & 0xFFu));
    }
    static int get32(std::span<const std::uint8_t> b, std::size_t at)
    {
        unsigned v = 0;
        for (std::size_t i = 0; i < 4; ++i)
            v |= static_cast<unsigned>(b[at + i]) << (8 * i);
        return static_cast<int>(v);
    }

    std::optional<RasterImage> decode(std::span<const std::uint8_t> bytes, std::string& error) const override
    {
        error.clear();
        if (bytes.size() < 9 || (bytes[0] != 'P' && bytes[0] != 'J'))
        {
            error = "not a fake picture";
            return std::nullopt;
        }
        RasterImage img;
        img.width = get32(bytes, 1);
        img.height = get32(bytes, 5);
        img.rgba.assign(bytes.begin() + 9, bytes.end());
        if (!img.valid())
        {
            error = "the fake picture is cut off";
            return std::nullopt;
        }
        return img;
    }

    bool encode(const RasterImage& image, ImageFormat format, int jpegQuality, std::vector<std::uint8_t>& out,
                std::string& error) const override
    {
        error.clear();
        if (!image.valid())
        {
            error = "the picture is empty";
            return false;
        }
        if (format == ImageFormat::Jpeg)
            lastQuality = jpegQuality;
        std::vector<std::uint8_t> bytes;
        bytes.push_back(format == ImageFormat::Png ? 'P' : 'J');
        put32(bytes, image.width);
        put32(bytes, image.height);
        bytes.insert(bytes.end(), image.rgba.begin(), image.rgba.end());
        out = std::move(bytes);
        return true;
    }
};

// One codec for every AppState a test makes, so that its file commands work.
FakeCodec& testCodec()
{
    static FakeCodec codec;
    return codec;
}

// A short stroke made by the real pen tool: one edit, one undo step. Draws a dot of `width` at
// (x, y), in the brush color (near black).
void drawDot(Artwork& art, float x = 5.0f, float y = 5.0f, float width = 3.0f)
{
    Brush brush;
    brush.width = width;
    ToolContext ctx{art, brush, 1.0f};
    PenTool pen;
    pen.pointerDown(ctx, Point{x, y}, PointerInfo{});
    pen.pointerUp(ctx, Point{x, y}, PointerInfo{});
}

// How many separate blobs of ink the picture has (8-connected pixels that are not the page color).
int dotCount(const Bitmap& b)
{
    std::vector<char> seen(static_cast<std::size_t>(b.width()) * static_cast<std::size_t>(b.height()), 0);
    auto idx = [&](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(b.width()) + static_cast<std::size_t>(x); };
    int blobs = 0;
    for (int y = 0; y < b.height(); ++y)
        for (int x = 0; x < b.width(); ++x)
        {
            if (b.at(x, y) == kPageColor || seen[idx(x, y)])
                continue;
            ++blobs;
            std::vector<std::pair<int, int>> todo{{x, y}};
            while (!todo.empty())
            {
                const auto [cx, cy] = todo.back();
                todo.pop_back();
                if (!b.contains(cx, cy) || seen[idx(cx, cy)] || b.at(cx, cy) == kPageColor)
                    continue;
                seen[idx(cx, cy)] = 1;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        todo.emplace_back(cx + dx, cy + dy);
            }
        }
    return blobs;
}

// Makes the document differ from before: one more dot, apart from the ones already there
// (so dotCount() counts the calls), as one undo step.
void drawOneStroke(AppState& s) { drawDot(s.artwork, 5.5f + 12.0f * static_cast<float>(dotCount(s.artwork.bitmap())), 5.5f, 3.0f); }

// How many pixels differ from the page color.
int inkedPixels(const Bitmap& b)
{
    int n = 0;
    for (int y = 0; y < b.height(); ++y)
        for (int x = 0; x < b.width(); ++x)
            n += b.at(x, y) == kPageColor ? 0 : 1;
    return n;
}

bool isBlank(const Bitmap& b) { return inkedPixels(b) == 0; }

std::string tempPath(const char* name) { return (std::filesystem::temp_directory_path() / name).string(); }
} // namespace

// The Shape tool held to one kind, for the rectangle and ellipse cases.
template <ShapeKind K>
class FixedShapeTool final : public BoxShapeTool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        ctx.shapes.kind = K;
        BoxShapeTool::pointerDown(ctx, docPos, info);
    }
};
using RectTool = FixedShapeTool<ShapeKind::Rectangle>;
using EllipseTool = FixedShapeTool<ShapeKind::Oval>;
