// The ports (core/image, core/clipboard, state/ports.hpp): the null objects AppState
// starts with, installing and removing an implementation, and the fakes the later
// phases will test their file and clipboard code against.

namespace
{
// A codec with a trivial format, so no liteui is needed: 'P' or 'J', width and
// height as 4 bytes each, then the pixels. Remembers the last JPEG quality.
class FakeCodec final : public ImageCodec
{
public:
    mutable int lastQuality = 0;

    std::optional<RasterImage> decode(std::span<const std::uint8_t> bytes, std::string& error) const override
    {
        error.clear();
        if (bytes.size() < 9 || (bytes[0] != 'P' && bytes[0] != 'J'))
        {
            error = "not a fake picture";
            return std::nullopt;
        }
        RasterImage img;
        img.width = static_cast<int>(bytes[1]);
        img.height = static_cast<int>(bytes[5]);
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
        std::vector<std::uint8_t> bytes(9, 0);
        bytes[0] = format == ImageFormat::Png ? 'P' : 'J';
        bytes[1] = static_cast<std::uint8_t>(image.width);
        bytes[5] = static_cast<std::uint8_t>(image.height);
        bytes.insert(bytes.end(), image.rgba.begin(), image.rgba.end());
        out = std::move(bytes);
        return true;
    }
};

// A clipboard that is a variable. `os` says whether the "system" takes a copy.
class FakeClipboard final : public ClipboardPort
{
public:
    bool os = true;
    std::optional<RasterImage> image;
    std::string text;

    bool hasImage() override { return image.has_value(); }
    std::optional<RasterImage> getImage() override { return image; }
    ClipboardStore setImage(const RasterImage& img) override
    {
        if (!img.valid())
            return ClipboardStore::Failed;
        image = img;
        text.clear(); // the newest copy wins
        return os ? ClipboardStore::System : ClipboardStore::ProcessOnly;
    }
    std::string getText() override { return text; }
    void setText(const std::string& utf8) override
    {
        text = utf8;
        image.reset();
    }
};

RasterImage portsImage(int w, int h)
{
    RasterImage img;
    img.width = w;
    img.height = h;
    for (int i = 0; i < w * h * 4; ++i)
        img.rgba.push_back(static_cast<std::uint8_t>(i * 7 + 3));
    return img;
}
} // namespace

TEST_CASE("RasterImage is valid only when its byte count matches its size", "[ports]")
{
    REQUIRE(portsImage(3, 2).valid());
    REQUIRE_FALSE(RasterImage{}.valid());

    RasterImage cut = portsImage(3, 2);
    cut.rgba.pop_back();
    REQUIRE_FALSE(cut.valid());

    RasterImage flat = portsImage(3, 2);
    flat.height = 0;
    REQUIRE_FALSE(flat.valid());

    RasterImage negative = portsImage(3, 2);
    negative.width = -3;
    REQUIRE_FALSE(negative.valid());
}

TEST_CASE("The null codec refuses to decode and to encode, and says why", "[ports]")
{
    const NullImageCodec codec;
    std::string error;
    const std::vector<std::uint8_t> bytes{1, 2, 3};
    REQUIRE_FALSE(codec.decode(bytes, error).has_value());
    REQUIRE_FALSE(error.empty());

    error.clear();
    std::vector<std::uint8_t> out{9};
    REQUIRE_FALSE(codec.encode(portsImage(2, 2), ImageFormat::Png, 90, out, error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(out == std::vector<std::uint8_t>{9}); // left as it was
}

TEST_CASE("The null clipboard holds nothing and accepts nothing", "[ports]")
{
    NullClipboard clip;
    REQUIRE_FALSE(clip.hasImage());
    REQUIRE_FALSE(clip.getImage().has_value());
    REQUIRE(clip.setImage(portsImage(2, 2)) == ClipboardStore::Failed);
    clip.setText("hello");
    REQUIRE(clip.getText().empty());
}

TEST_CASE("Ports start as the null objects, so nothing has to check for a missing one", "[ports]")
{
    const Ports ports;
    std::string error;
    REQUIRE_FALSE(ports.imageCodec().decode(std::vector<std::uint8_t>{1}, error).has_value());
    REQUIRE_FALSE(ports.clipboard().hasImage());
    REQUIRE(ports.clipboard().setImage(portsImage(1, 1)) == ClipboardStore::Failed);
}

TEST_CASE("Ports use what is installed and go back to the null objects on nullptr", "[ports]")
{
    Ports ports;
    FakeCodec codec;
    FakeClipboard clip;
    ports.useImageCodec(&codec);
    ports.useClipboard(&clip);
    REQUIRE(&ports.imageCodec() == &codec);
    REQUIRE(&ports.clipboard() == &clip);

    ports.useImageCodec(nullptr);
    ports.useClipboard(nullptr);
    REQUIRE(&ports.imageCodec() != &codec);
    REQUIRE(&ports.clipboard() != &clip);
    std::vector<std::uint8_t> out;
    std::string error;
    REQUIRE_FALSE(ports.imageCodec().encode(portsImage(1, 1), ImageFormat::Png, 90, out, error));
    REQUIRE(ports.clipboard().setImage(portsImage(1, 1)) == ClipboardStore::Failed);
}

TEST_CASE("AppState carries the ports, and an installed fake is what its users get", "[ports][app]")
{
    AppState state;
    FakeCodec codec;
    state.ports.useImageCodec(&codec);

    const RasterImage img = portsImage(4, 3);
    std::vector<std::uint8_t> bytes;
    std::string error;
    REQUIRE(state.ports.imageCodec().encode(img, ImageFormat::Png, 90, bytes, error));
    const std::optional<RasterImage> back = state.ports.imageCodec().decode(bytes, error);
    REQUIRE(back.has_value());
    REQUIRE(back->width == 4);
    REQUIRE(back->height == 3);
    REQUIRE(back->rgba == img.rgba);
}

TEST_CASE("The fake codec: a cut-off or unknown file is refused with a reason, a good one round trips", "[ports]")
{
    FakeCodec codec;
    const RasterImage img = portsImage(5, 4);
    std::vector<std::uint8_t> bytes;
    std::string error;
    REQUIRE(codec.encode(img, ImageFormat::Jpeg, 73, bytes, error));
    REQUIRE(codec.lastQuality == 73);

    // every proper prefix is refused: all or nothing, as a real reader must be
    for (std::size_t n = 0; n < bytes.size(); ++n)
    {
        error.clear();
        const std::span<const std::uint8_t> prefix(bytes.data(), n);
        REQUIRE_FALSE(codec.decode(prefix, error).has_value());
        REQUIRE_FALSE(error.empty());
    }
    REQUIRE(codec.decode(bytes, error).has_value());
    REQUIRE(error.empty());
}

TEST_CASE("The fake clipboard keeps only the newest copy and reports where it went", "[ports]")
{
    FakeClipboard clip;
    REQUIRE(clip.setImage(portsImage(2, 2)) == ClipboardStore::System);
    REQUIRE(clip.hasImage());
    REQUIRE(clip.getImage()->width == 2);

    clip.setText("later");
    REQUIRE_FALSE(clip.hasImage());
    REQUIRE(clip.getText() == "later");

    clip.os = false;
    REQUIRE(clip.setImage(portsImage(3, 1)) == ClipboardStore::ProcessOnly);
    REQUIRE(clip.getText().empty());
    REQUIRE(clip.setImage(RasterImage{}) == ClipboardStore::Failed);
    REQUIRE(clip.getImage()->width == 3); // a refused copy leaves the last good one
}
