// Opening and saving pictures: io/image_file.hpp and io/atomic_file.hpp, against the
// fake codec (tests/cases/helpers.inc).

namespace
{
Bitmap sampleBitmap()
{
    Bitmap b(7, 5, Rgba8{255, 255, 255, 255});
    b.at(0, 0) = Rgba8{1, 2, 3, 255};
    b.at(6, 4) = Rgba8{9, 8, 7, 255};
    return b;
}
} // namespace

TEST_CASE("imagefile formatForPath picks JPEG for .jpg and .jpeg in any case, PNG for the rest", "[imagefile]")
{
    REQUIRE(imagefile::formatForPath("a.jpg") == ImageFormat::Jpeg);
    REQUIRE(imagefile::formatForPath("/x/y/a.JPEG") == ImageFormat::Jpeg);
    REQUIRE(imagefile::formatForPath("a.JpG") == ImageFormat::Jpeg);
    REQUIRE(imagefile::formatForPath("a.png") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("a.litepaint") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("jpg") == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("") == ImageFormat::Png);
}

TEST_CASE("imagefile save then open gives the same picture, as PNG and as JPEG", "[imagefile]")
{
    FakeCodec codec;
    for (const char* name : {"paint_test_if_a.png", "paint_test_if_b.jpg"})
    {
        const std::string path = tempPath(name);
        std::string error;
        REQUIRE(imagefile::save(sampleBitmap(), path, codec, error));
        REQUIRE(error.empty());
        std::optional<Bitmap> back = imagefile::open(path, codec, error);
        REQUIRE(back.has_value());
        REQUIRE(must(back) == sampleBitmap());
        std::filesystem::remove(path);
    }
}

TEST_CASE("imagefile save uses JPEG quality 90 for a JPEG", "[imagefile]")
{
    FakeCodec codec;
    const std::string path = tempPath("paint_test_if_q.jpeg");
    std::string error;
    REQUIRE(imagefile::save(sampleBitmap(), path, codec, error));
    REQUIRE(codec.lastQuality == 90);
    std::filesystem::remove(path);
}

TEST_CASE("imagefile save writes the format the name asks for", "[imagefile]")
{
    FakeCodec codec;
    std::string error;
    const std::string png = tempPath("paint_test_if_fmt.png"), jpg = tempPath("paint_test_if_fmt.JPG");
    REQUIRE(imagefile::save(sampleBitmap(), png, codec, error));
    REQUIRE(imagefile::save(sampleBitmap(), jpg, codec, error));
    std::ifstream a(png, std::ios::binary), b(jpg, std::ios::binary);
    REQUIRE(a.get() == 'P');
    REQUIRE(b.get() == 'J');
    a.close();
    b.close();
    std::filesystem::remove(png);
    std::filesystem::remove(jpg);
}

TEST_CASE("imagefile open of a missing file says it cannot be read", "[imagefile]")
{
    FakeCodec codec;
    std::string error;
    REQUIRE_FALSE(imagefile::open("/definitely/not/here/x.png", codec, error).has_value());
    REQUIRE(error == "The file cannot be read");
}

TEST_CASE("imagefile open of a file the codec cannot read gives the codec's reason", "[imagefile]")
{
    FakeCodec codec;
    const std::string path = tempPath("paint_test_if_bad.png");
    std::ofstream(path, std::ios::binary) << "this is not a picture at all";
    std::string error;
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE(error == "not a fake picture");
    std::filesystem::remove(path);
}

TEST_CASE("imagefile open with no codec installed refuses a picture", "[imagefile]")
{
    FakeCodec fake;
    const std::string path = tempPath("paint_test_if_null.png");
    std::string error;
    REQUIRE(imagefile::save(sampleBitmap(), path, fake, error));
    const NullImageCodec none;
    REQUIRE_FALSE(imagefile::open(path, none, error).has_value());
    REQUIRE(error == "No image codec is installed");
    std::filesystem::remove(path);
}

TEST_CASE("imagefile open refuses a picture bigger than the picture limit", "[imagefile]")
{
    // The fake codec reads any size it is told, so a header that claims 9000 x 1 is enough.
    const std::string path = tempPath("paint_test_if_big.png");
    {
        std::vector<std::uint8_t> bytes{'P'};
        FakeCodec::put32(bytes, 9000);
        FakeCodec::put32(bytes, 1);
        bytes.insert(bytes.end(), 9000uz * 4uz, 0);
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    FakeCodec codec;
    std::string error;
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE(error == "The picture is larger than 8192 x 8192 pixels");
    std::filesystem::remove(path);
}

TEST_CASE("imagefile open paints transparent and translucent pixels over the white page", "[imagefile]")
{
    FakeCodec codec;
    Bitmap b(3, 1, Rgba8{0, 0, 0, 0});
    b.at(1, 0) = Rgba8{0, 0, 0, 128};
    b.at(2, 0) = Rgba8{10, 20, 30, 255};
    const std::string path = tempPath("paint_test_if_alpha.png");
    std::vector<std::uint8_t> bytes;
    std::string error;
    REQUIRE(codec.encode(b.toImage(), ImageFormat::Png, 90, bytes, error));
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    const std::optional<Bitmap> got = imagefile::open(path, codec, error);
    REQUIRE(got.has_value());
    REQUIRE(must(got).at(0, 0) == kPageColor);
    REQUIRE(must(got).at(1, 0) == raster::over(kPageColor, Rgba8{0, 0, 0, 128}));
    REQUIRE(must(got).at(2, 0) == Rgba8{10, 20, 30, 255});
    std::filesystem::remove(path);
}

TEST_CASE("imagefile open reads an old .litepaint file by drawing its strokes", "[imagefile]")
{
    const std::string path = tempPath("paint_test_if_old.litepaint");
    std::ofstream(path) << "LITEPAINT3\n100 60\n1\n0 255 0 0 255 9 2\n10.5 30.5\n90.5 30.5\n";
    FakeCodec codec; // the codec is not asked: the bytes begin with LITEPAINT
    std::string error;
    const std::optional<Bitmap> b = imagefile::open(path, codec, error);
    REQUIRE(b.has_value());
    REQUIRE(must(b).width() == 100);
    REQUIRE(must(b).height() == 60);
    REQUIRE(must(b).at(50, 30) == Rgba8{255, 0, 0, 255});
    REQUIRE(must(b).at(50, 5) == kPageColor);
    std::filesystem::remove(path);
}

TEST_CASE("imagefile open refuses a damaged .litepaint file", "[imagefile]")
{
    const std::string path = tempPath("paint_test_if_olddamaged.litepaint");
    std::ofstream(path) << "LITEPAINT3\n100 60\n2\n0 255 0 0 255 9 2\n10.5 30.5\n";
    FakeCodec codec;
    std::string error;
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE(error == "Not a valid LitePaint file");
    std::filesystem::remove(path);
}

TEST_CASE("imagefile open of an empty file fails with a reason", "[imagefile]")
{
    const std::string path = tempPath("paint_test_if_empty.png");
    std::ofstream(path).close();
    FakeCodec codec;
    std::string error;
    REQUIRE_FALSE(imagefile::open(path, codec, error).has_value());
    REQUIRE_FALSE(error.empty());
    std::filesystem::remove(path);
}

TEST_CASE("imagefile save replaces an existing file and leaves no temporary file", "[imagefile]")
{
    namespace fs = std::filesystem;
    FakeCodec codec;
    const std::string path = tempPath("paint_test_if_atomic.png");
    std::string error;
    REQUIRE(imagefile::save(Bitmap(2, 2, Rgba8{1, 1, 1, 255}), path, codec, error));
    REQUIRE(imagefile::save(Bitmap(3, 3, Rgba8{2, 2, 2, 255}), path, codec, error));
    REQUIRE_FALSE(fs::exists(path + ".tmp"));
    const std::optional<Bitmap> back = imagefile::open(path, codec, error);
    REQUIRE(back.has_value());
    REQUIRE(must(back).width() == 3);
    fs::remove(path);
}

TEST_CASE("imagefile failed save keeps the old file and says why", "[imagefile]")
{
    namespace fs = std::filesystem;
    FakeCodec codec;
    const std::string path = tempPath("paint_test_if_atomic_fail.png");
    std::string error;
    REQUIRE(imagefile::save(Bitmap(2, 2, Rgba8{1, 1, 1, 255}), path, codec, error));

    fs::create_directory(path + ".tmp"); // the temporary file cannot be created
    REQUIRE_FALSE(imagefile::save(Bitmap(3, 3, Rgba8{2, 2, 2, 255}), path, codec, error));
    REQUIRE(error == "The file cannot be written");
    fs::remove(path + ".tmp");

    const std::optional<Bitmap> back = imagefile::open(path, codec, error);
    REQUIRE(back.has_value()); // the old file is intact
    REQUIRE(must(back).width() == 2);
    fs::remove(path);
}

TEST_CASE("imagefile save into a missing folder fails cleanly", "[imagefile]")
{
    FakeCodec codec;
    std::string error;
    REQUIRE_FALSE(imagefile::save(sampleBitmap(), "/definitely/not/here/x.png", codec, error));
    REQUIRE(error == "The file cannot be written");
}

TEST_CASE("imagefile save reports an encoder failure and writes nothing", "[imagefile]")
{
    FakeCodec codec;
    const std::string path = tempPath("paint_test_if_encfail.png");
    std::string error;
    REQUIRE_FALSE(imagefile::save(Bitmap{}, path, codec, error)); // the empty picture cannot be encoded
    REQUIRE(error == "the picture is empty");
    REQUIRE_FALSE(std::filesystem::exists(path));
}

TEST_CASE("fileio writeAtomically does not leave a half file when the writer fails", "[imagefile]")
{
    const std::string path = tempPath("paint_test_if_halfwrite.bin");
    REQUIRE(fileio::writeAtomically(path, [](std::ostream& o) { o << "old"; }));
    const bool ok = fileio::writeAtomically(path, [](std::ostream& o) { o << "new"; o.setstate(std::ios::badbit); });
    REQUIRE_FALSE(ok);
    REQUIRE_FALSE(std::filesystem::exists(path + ".tmp"));
    std::string text;
    {
        std::ifstream in(path);
        in >> text;
    } // closed before the remove: Windows cannot delete a file that is still open
    REQUIRE(text == "old");
    std::filesystem::remove(path);
}
