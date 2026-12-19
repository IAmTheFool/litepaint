
// OpenRaster files (io/ora_file.hpp): the layers kept in a file. Written and read through
// the fake codec; "python ora" is an .ora made by Python's zipfile (deflated, a nested stack, a text layer,
// quotes and entities, layers at an offset) in the format any other program would write.
#include "io/ora_file.hpp"

namespace
{
constexpr std::uint8_t kPythonOra[] = {0x50, 0x4B, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x00, 0xC7, 0x9A, 0xF0, 0x8C, 0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x6D, 0x69, 0x6D, 0x65, 0x74, 0x79, 0x70, 0x65, 0x69, 0x6D, 0x61, 0x67, 0x65, 0x2F, 0x6F, 0x70, 0x65, 0x6E, 0x72, 0x61, 0x73, 0x74, 0x65, 0x72, 0x50, 0x4B, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0xBB, 0x7A, 0xD1, 0x00, 0x2D, 0x01, 0x00, 0x00, 0x05, 0x02, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x73, 0x74, 0x61, 0x63, 0x6B, 0x2E, 0x78, 0x6D, 0x6C, 0x5D, 0x91, 0xC1, 0x6E, 0x83, 0x30, 0x0C, 0x40, 0xEF, 0xFD, 0x0A, 0xCF, 0x93, 0xEA, 0x13, 0x81, 0x96, 0x76, 0x9A, 0x56, 0x42, 0x6F, 0xD3, 0x3E, 0xA0, 0xFB, 0x80, 0x94, 0x44, 0x10, 0x8D, 0x90, 0x0C, 0x42, 0x57, 0xFE, 0x7E, 0x10, 0x2A, 0xD6, 0xEE, 0x12, 0xC5, 0x4E, 0xF2, 0xFC, 0xEC, 0x64, 0xC7, 0xAB, 0xA9, 0xE1, 0xA2, 0xDA, 0x4E, 0xDB, 0x86, 0xD3, 0x86, 0x25, 0x04, 0xAA, 0x29, 0xAC, 0xD4, 0x4D, 0xC9, 0xE9, 0xF3, 0xF4, 0x1E, 0xBD, 0xD2, 0x31, 0x5F, 0x65, 0x4F, 0x51, 0x04, 0x46, 0x48, 0x05, 0xE7, 0x01, 0x2A, 0xD1, 0x48, 0x88, 0xA2, 0x31, 0xAB, 0x8D, 0x28, 0x15, 0xFC, 0x70, 0x7C, 0x41, 0xA8, 0x38, 0xEE, 0x70, 0x21, 0x61, 0xC2, 0x12, 0x96, 0x62, 0xBE, 0x82, 0xAC, 0xF3, 0xA2, 0xF8, 0x02, 0xEB, 0x44, 0xA1, 0xFD, 0xC0, 0x71, 0x83, 0xD0, 0x08, 0xA3, 0x38, 0xB6, 0xD6, 0xFA, 0xE9, 0x02, 0x64, 0xB5, 0x18, 0x54, 0x3B, 0x67, 0xE9, 0x64, 0x1D, 0xAC, 0x85, 0x71, 0x07, 0xC0, 0xEF, 0xDE, 0x7A, 0x25, 0x11, 0xD6, 0xCF, 0xDB, 0x34, 0x3D, 0x10, 0x74, 0x6D, 0xC1, 0x49, 0x0A, 0x2F, 0x62, 0x6F, 0x1D, 0x73, 0x4D, 0x49, 0x70, 0xD1, 0x9D, 0x3E, 0xEB, 0x7A, 0x02, 0x53, 0xD8, 0xD7, 0x8A, 0x96, 0x52, 0xC4, 0xF6, 0x04, 0x57, 0x4E, 0x3B, 0x82, 0x31, 0x48, 0x09, 0x0A, 0x6B, 0x9C, 0xED, 0xB4, 0x57, 0x91, 0x75, 0x9C, 0xBA, 0x4B, 0xF9, 0x66, 0xFA, 0xDA, 0x6B, 0x57, 0x0F, 0x14, 0x07, 0x11, 0xAF, 0xAE, 0xFE, 0x66, 0x27, 0x20, 0x04, 0x41, 0x0D, 0x47, 0x0A, 0x26, 0x38, 0x52, 0xC6, 0x35, 0xAF, 0x74, 0x16, 0x4F, 0x67, 0xE1, 0xC5, 0xDC, 0xDC, 0xFC, 0xA4, 0x6C, 0x6D, 0xEF, 0x42, 0x47, 0x0F, 0x2D, 0xE1, 0x87, 0x96, 0x52, 0x35, 0x18, 0xFC, 0x31, 0xF8, 0x1B, 0x2D, 0x27, 0x7F, 0xBC, 0xF7, 0xC7, 0xEA, 0x76, 0x6D, 0x99, 0x54, 0xC2, 0xB6, 0x7B, 0x9C, 0xC5, 0xE2, 0x50, 0xE7, 0xFF, 0xB0, 0xF0, 0x9E, 0x79, 0xB6, 0xDE, 0x5B, 0x33, 0x63, 0xFF, 0x86, 0xCD, 0x92, 0x07, 0xF9, 0x89, 0xB6, 0xC0, 0xB2, 0x38, 0xFC, 0x5F, 0xBE, 0xFA, 0x05, 0x50, 0x4B, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0x54, 0x27, 0x9B, 0x3B, 0x0E, 0x00, 0x00, 0x00, 0x2D, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x2F, 0x74, 0x6F, 0x70, 0x2E, 0x70, 0x6E, 0x67, 0x0B, 0x60, 0x66, 0x60, 0x60, 0x00, 0xE1, 0x13, 0x0C, 0x0C, 0xFF, 0x09, 0x61, 0x00, 0x50, 0x4B, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0x9B, 0x7B, 0xA1, 0xE6, 0x0F, 0x00, 0x00, 0x00, 0x69, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x2F, 0x6D, 0x69, 0x64, 0x2E, 0x70, 0x6E, 0x67, 0x0B, 0x60, 0x63, 0x60, 0x60, 0x60, 0x01, 0x62, 0x86, 0x13, 0x0C, 0xFF, 0x69, 0x89, 0x01, 0x50, 0x4B, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0x8F, 0xCB, 0x55, 0x03, 0x0E, 0x00, 0x00, 0x00, 0x69, 0x00, 0x00, 0x00, 0x0F, 0x00, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x2F, 0x62, 0x6F, 0x74, 0x74, 0x6F, 0x6D, 0x2E, 0x70, 0x6E, 0x67, 0x0B, 0x60, 0x63, 0x60, 0x60, 0x60, 0x61, 0x00, 0x81, 0x13, 0xFF, 0x69, 0x89, 0x01, 0x50, 0x4B, 0x01, 0x02, 0x14, 0x03, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x00, 0xC7, 0x9A, 0xF0, 0x8C, 0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x6D, 0x69, 0x6D, 0x65, 0x74, 0x79, 0x70, 0x65, 0x50, 0x4B, 0x01, 0x02, 0x14, 0x03, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0xBB, 0x7A, 0xD1, 0x00, 0x2D, 0x01, 0x00, 0x00, 0x05, 0x02, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x36, 0x00, 0x00, 0x00, 0x73, 0x74, 0x61, 0x63, 0x6B, 0x2E, 0x78, 0x6D, 0x6C, 0x50, 0x4B, 0x01, 0x02, 0x14, 0x03, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0x54, 0x27, 0x9B, 0x3B, 0x0E, 0x00, 0x00, 0x00, 0x2D, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x8A, 0x01, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x2F, 0x74, 0x6F, 0x70, 0x2E, 0x70, 0x6E, 0x67, 0x50, 0x4B, 0x01, 0x02, 0x14, 0x03, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0x9B, 0x7B, 0xA1, 0xE6, 0x0F, 0x00, 0x00, 0x00, 0x69, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0xC2, 0x01, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x2F, 0x6D, 0x69, 0x64, 0x2E, 0x70, 0x6E, 0x67, 0x50, 0x4B, 0x01, 0x02, 0x14, 0x03, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xD4, 0x4D, 0x92, 0x5D, 0x8F, 0xCB, 0x55, 0x03, 0x0E, 0x00, 0x00, 0x00, 0x69, 0x00, 0x00, 0x00, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0xFB, 0x01, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x2F, 0x62, 0x6F, 0x74, 0x74, 0x6F, 0x6D, 0x2E, 0x70, 0x6E, 0x67, 0x50, 0x4B, 0x05, 0x06, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x05, 0x00, 0x1E, 0x01, 0x00, 0x00, 0x36, 0x02, 0x00, 0x00, 0x00, 0x00};

ArtworkSnapshot layeredSnapshot()
{
    Artwork art(8, 6);
    paintPixel(art, 1, 1, kRedPx);
    layerops::addLayer(art);
    paintPixel(art, 2, 2, kBluePx);
    layerops::renameLayer(art, 1, "Ink & <paint> \"quoted\" 'x' \xC3\xA9");
    layerops::setLayerOpacity(art, 1, 77);
    layerops::addLayer(art);
    paintPixel(art, 3, 3, kRedPx);
    layerops::setLayerVisible(art, 2, false);
    return art.snapshot(true);
}

std::string tempOra(const char* name) { return (std::filesystem::temp_directory_path() / name).string(); }
} // namespace

TEST_CASE("Opacity text round-trips every value and refuses nonsense", "[ora]")
{
    for (int v = 0; v < 256; ++v)
        REQUIRE(ora::parseOpacity(ora::opacityText(static_cast<std::uint8_t>(v))) == std::optional<std::uint8_t>(v));
    REQUIRE(ora::opacityText(255) == "1.0000");
    REQUIRE(ora::opacityText(0) == "0.0000");
    REQUIRE(ora::parseOpacity("0.5") == std::optional<std::uint8_t>(128));
    REQUIRE(ora::parseOpacity(".25") == std::optional<std::uint8_t>(64));
    REQUIRE(ora::parseOpacity("1") == std::optional<std::uint8_t>(255));
    for (const char* bad : {"", "x", "-0.1", "1.5", "0.5x", "nan", "1e9"})
        REQUIRE_FALSE(ora::parseOpacity(bad));
}

TEST_CASE("XML text is escaped and unescaped, including numeric entities", "[ora]")
{
    const std::string odd = "a & b < c > \"d\" 'e' \xC3\xA9";
    REQUIRE(ora::unescapeXml(ora::escapeXml(odd)) == odd);
    REQUIRE(ora::unescapeXml("&#233;&#xE9;&#x1F600;") == "\xC3\xA9\xC3\xA9\xF0\x9F\x98\x80");
    REQUIRE(ora::unescapeXml("&bogus; & &#0; &#xZZ;") == "&bogus; & &#0; &#xZZ;"); // left alone
}

TEST_CASE("Layers survive a round trip: pixels, names, visibility, opacity and order", "[ora]")
{
    const ArtworkSnapshot snap = layeredSnapshot();
    std::string err;
    const auto file = ora::encode(snap, testCodec(), err);
    REQUIRE(file);
    REQUIRE(std::string(need(file).begin() + 30, need(file).begin() + 38) == "mimetype");
    REQUIRE(std::string(need(file).begin() + 38, need(file).begin() + 54) == "image/openraster"); // stored, first

    const auto layers = ora::decode(need(file), testCodec(), err);
    REQUIRE(layers);
    REQUIRE(need(layers).size() == 3);
    for (std::size_t i = 0; i < 3; ++i)
    {
        REQUIRE(need(layers)[i].bitmap == snap.layers[i].bitmap);
        REQUIRE(need(layers)[i].name == snap.layers[i].name);
        REQUIRE(need(layers)[i].visible == snap.layers[i].visible);
        REQUIRE(need(layers)[i].opacity == snap.layers[i].opacity);
    }
    REQUIRE(need(layers)[1].opacity == 77);
    REQUIRE_FALSE(need(layers)[2].visible);
}

TEST_CASE("The file also holds the merged picture and a thumbnail of at most 256 pixels", "[ora]")
{
    Artwork art(600, 300);
    paintPixel(art, 10, 10, kRedPx);
    layerops::addLayer(art);
    const ArtworkSnapshot snap = art.snapshot(true);
    std::string err;
    const auto file = need(ora::encode(snap, testCodec(), err));
    zip::Reader r;
    REQUIRE(r.open(file, err));
    const auto merged = testCodec().decode(need(r.read("mergedimage.png", 1 << 24, err)), err);
    REQUIRE(merged);
    REQUIRE(need(merged).width == 600);
    const auto thumb = testCodec().decode(need(r.read("Thumbnails/thumbnail.png", 1 << 24, err)), err);
    REQUIRE(thumb);
    REQUIRE(need(thumb).width == 256);
    REQUIRE(need(thumb).height == 128);
    REQUIRE(r.has("data/layer0.png"));
    REQUIRE(r.has("data/layer1.png"));
    REQUIRE_FALSE(r.has("data/layer2.png"));
}

TEST_CASE("A snapshot without layers is saved as one layer", "[ora]")
{
    Artwork art(5, 5);
    paintPixel(art, 1, 1, kRedPx);
    ArtworkSnapshot snap = art.snapshot(); // no layers copied
    REQUIRE(snap.layers.empty());
    std::string err;
    const auto layers = ora::decode(need(ora::encode(snap, testCodec(), err)), testCodec(), err);
    REQUIRE(layers);
    REQUIRE(need(layers).size() == 1);
    REQUIRE(need(layers).front().bitmap == art.bitmap());
    REQUIRE(need(layers).front().name == "Background");
}

TEST_CASE("An .ora from another program reads: deflate, offsets, hidden, nesting, quotes", "[ora]")
{
    std::string err;
    const auto layers = ora::decode(kPythonOra, testCodec(), err);
    REQUIRE(layers);
    REQUIRE(err.empty());
    REQUIRE(need(layers).size() == 3); // the text layer is skipped
    const Layer& bottom = need(layers)[0];
    const Layer& mid = need(layers)[1];
    const Layer& top = need(layers)[2];
    REQUIRE(bottom.bitmap.width() == 6);
    REQUIRE(bottom.bitmap.height() == 4);
    REQUIRE(bottom.name == "Layer 1"); // an empty name gets a numbered one
    REQUIRE(bottom.bitmap.at(5, 3) == Rgba8{0, 0, 200, 255});
    REQUIRE(mid.name == "Hidden");
    REQUIRE_FALSE(mid.visible);
    REQUIRE(mid.opacity == 64);
    REQUIRE(top.name == "Top & \"quoted\" \xC3\xA9");
    REQUIRE(top.opacity == 128);
    REQUIRE(top.bitmap.at(4, 3) == Rgba8{200, 0, 0, 255}); // placed at x 4, y 3...
    REQUIRE(top.bitmap.at(5, 3) == Rgba8{200, 0, 0, 255});
    REQUIRE(top.bitmap.at(3, 3) == Rgba8{0, 0, 0, 0});     // ...the rest transparent
    REQUIRE(top.bitmap.width() == 6);                      // and cut to the image
}

TEST_CASE("Files that are not usable OpenRaster are refused with a reason", "[ora]")
{
    std::string err;
    REQUIRE_FALSE(ora::decode(std::vector<std::uint8_t>{1, 2, 3}, testCodec(), err));
    REQUIRE_FALSE(err.empty());

    auto zipOf = [](std::initializer_list<std::pair<std::string, std::string>> entries)
    {
        zip::Writer w;
        for (const auto& [n, d] : entries)
            w.add(n, d);
        return need(w.finish());
    };
    REQUIRE_FALSE(ora::decode(zipOf({{"mimetype", "image/openraster"}}), testCodec(), err)); // no stack.xml
    REQUIRE_FALSE(ora::decode(zipOf({{"mimetype", "text/plain"}, {"stack.xml", "<image/>"}}), testCodec(), err));
    REQUIRE(err == "Not an OpenRaster file");
    REQUIRE_FALSE(ora::decode(zipOf({{"stack.xml", "<image w=\"2\" h=\"2\"><stack></stack></image>"}}), testCodec(), err));
    REQUIRE(err == "The file has no layers");
    REQUIRE_FALSE(ora::decode(zipOf({{"stack.xml", "<image><stack><layer src=\"data/a.png\"/></stack></image>"}}), testCodec(), err));
    REQUIRE(err.find("data/a.png") != std::string::npos); // names the missing entry
    REQUIRE_FALSE(ora::decode(zipOf({{"stack.xml", "<image><stack><layer src=\"d.png\"/></stack></image>"}, {"d.png", "not a picture at all"}}),
                              testCodec(), err));

    std::string many = "<image w=\"2\" h=\"2\"><stack>";
    for (std::size_t i = 0; i <= kMaxLayers; ++i)
        many += "<layer src=\"d.png\"/>";
    REQUIRE_FALSE(ora::decode(zipOf({{"stack.xml", many + "</stack></image>"}}), testCodec(), err));
    REQUIRE(err.find("more than") != std::string::npos);
}

TEST_CASE("A layer bigger than the image is cut, and a file without a size takes the bottom layer's", "[ora]")
{
    std::string err;
    Bitmap big(5, 5, kRedPx);
    zip::Writer w;
    w.add("stack.xml", "<image><stack><layer src=\"a.png\" x=\"-1\" y=\"-1\"/></stack></image>");
    std::vector<std::uint8_t> png;
    REQUIRE(testCodec().encode(big.toImage(), ImageFormat::Png, 90, png, err));
    w.add("a.png", png);
    const auto layers = ora::decode(need(w.finish()), testCodec(), err);
    REQUIRE(layers);
    REQUIRE(need(layers).front().bitmap.width() == 5);
    REQUIRE(need(layers).front().bitmap.at(0, 0) == kRedPx);
}

TEST_CASE("Save and open an .ora file on disk", "[ora][file]")
{
    const std::string path = tempOra("litepaint_test_layers.ora");
    const ArtworkSnapshot snap = layeredSnapshot();
    std::string err;
    REQUIRE(ora::save(snap, path, testCodec(), err));
    const auto layers = ora::open(path, testCodec(), err);
    REQUIRE(layers);
    REQUIRE(need(layers).size() == 3);
    REQUIRE(need(layers)[1].bitmap == snap.layers[1].bitmap);
    std::filesystem::remove(path);
    REQUIRE_FALSE(ora::open(path, testCodec(), err));
    REQUIRE(err == "The file cannot be read");
    REQUIRE_FALSE(ora::save(snap, "/nonexistent-dir-xyz/a.ora", testCodec(), err));
}

TEST_CASE("Random damage to an .ora never crashes the reader", "[ora]")
{
    std::string err;
    const std::vector<std::uint8_t> good = need(ora::encode(layeredSnapshot(), testCodec(), err));
    std::mt19937 rng(5);
    for (int i = 0; i < 500; ++i)
    {
        std::vector<std::uint8_t> d = good;
        for (int k = 0; k < 6; ++k)
            d[rng() % d.size()] = static_cast<std::uint8_t>(rng());
        if (i % 7 == 0)
            d.resize(rng() % d.size());
        (void)ora::decode(d, testCodec(), err);
    }
    SUCCEED();
}

// ---- through the document: Save, Save As, Open, and what a flat format does to layers ----

namespace
{
void fillLayered(AppState& s)
{
    s.ports.useImageCodec(&testCodec());
    s.newDocument(16, 12);
    paintPixel(s.artwork, 1, 1, kRedPx);
    layerops::addLayer(s.artwork);
    paintPixel(s.artwork, 2, 2, kBluePx);
    layerops::renameLayer(s.artwork, 1, "Ink");
}
} // namespace

TEST_CASE(".ora is a name we write, with no questions asked", "[ora][saveas]")
{
    REQUIRE(imagefile::canSaveTo("a.ora"));
    REQUIRE(imagefile::canSaveTo("A.ORA"));
    REQUIRE(imagefile::isOra("/x/y.Ora"));
    REQUIRE_FALSE(imagefile::isOra("a.ora.png"));
    REQUIRE(imagefile::saveKindFor("a.ora") == imagefile::SaveKind::Direct);
    REQUIRE(imagefile::suggestedSaveName("/a/b/layers.ora") == "layers.ora");
    REQUIRE(picturefile::flattens("a.png", 2));
    REQUIRE_FALSE(picturefile::flattens("a.png", 1));
    REQUIRE_FALSE(picturefile::flattens("a.ora", 5));
}

TEST_CASE("Save to .ora and Open bring the layers back, clean, with the top layer lit", "[ora][file]")
{
    const std::string path = tempOra("litepaint_doc.ora");
    AppState a;
    fillLayered(a);
    REQUIRE(a.saveFile(path));
    REQUIRE_FALSE(a.dirty());
    REQUIRE(a.notice.current() == "Saved litepaint_doc.ora");

    AppState b;
    b.ports.useImageCodec(&testCodec());
    std::string err;
    REQUIRE(b.loadFrom(path, testCodec(), err));
    REQUIRE(b.artwork.layerCount() == 2);
    REQUIRE(b.artwork.activeLayer() == 1);
    REQUIRE(b.artwork.layers()[1].name == "Ink");
    REQUIRE(b.artwork.layers()[0].bitmap == a.artwork.layers()[0].bitmap);
    REQUIRE(b.artwork.layers()[1].bitmap == a.artwork.layers()[1].bitmap);
    REQUIRE_FALSE(b.dirty());
    REQUIRE_FALSE(b.artwork.canUndo()); // an opened file starts a new history
    std::filesystem::remove(path);
}

TEST_CASE("Async save and open of an .ora keep the layers", "[ora][file_jobs]")
{
    const std::string path = tempOra("litepaint_async.ora");
    AppState a;
    fillLayered(a);
    JobResult got = JobResult::Failed;
    REQUIRE(saveFileAsync(a, path, [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Ok);
    REQUIRE_FALSE(a.dirty());
    REQUIRE(a.notice.current() == "Saved litepaint_async.ora");

    AppState b;
    b.ports.useImageCodec(&testCodec());
    got = JobResult::Failed;
    REQUIRE(openFileAsync(b, path, [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Ok);
    REQUIRE(b.artwork.layerCount() == 2);
    REQUIRE(b.artwork.layers()[1].bitmap.at(2, 2) == kBluePx);
    REQUIRE(b.notice.current() == "Opened litepaint_async.ora");
    std::filesystem::remove(path);
}

TEST_CASE("Saving several layers to a flat format writes the picture as seen and leaves the document unsaved", "[ora][file]")
{
    const std::string path = tempOra("litepaint_flat.png");
    AppState a;
    fillLayered(a);
    REQUIRE(a.saveFile(path));
    REQUIRE(a.dirty()); // the layers are not in the file: closing must still ask
    REQUIRE(a.notice.current().find("one flat picture") != std::string::npos);
    REQUIRE(a.currentPath == path);

    AppState b;
    b.ports.useImageCodec(&testCodec());
    std::string err;
    REQUIRE(b.loadFrom(path, testCodec(), err));
    REQUIRE(b.artwork.layerCount() == 1);
    REQUIRE(b.artwork.bitmap() == a.artwork.flat());
    std::filesystem::remove(path);

    // The same through the background job.
    AppState c;
    fillLayered(c);
    JobResult got = JobResult::Failed;
    REQUIRE(saveFileAsync(c, path, [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Ok);
    REQUIRE(c.dirty());
    REQUIRE(c.notice.current().find("one flat picture") != std::string::npos);
    std::filesystem::remove(path);
}

TEST_CASE("One layer saved to PNG is clean as before", "[ora][file]")
{
    const std::string path = tempOra("litepaint_one.png");
    AppState a;
    a.ports.useImageCodec(&testCodec());
    a.newDocument(10, 10);
    paintPixel(a.artwork, 1, 1, kRedPx);
    REQUIRE(a.saveFile(path));
    REQUIRE_FALSE(a.dirty());
    REQUIRE(a.notice.current() == "Saved litepaint_one.png");
    std::filesystem::remove(path);
}

TEST_CASE("A damaged .ora leaves the open document alone", "[ora][file]")
{
    const std::string path = tempOra("litepaint_bad.ora");
    {
        std::ofstream f(path, std::ios::binary);
        f << "PK this is not really a zip file";
    }
    AppState a;
    fillLayered(a);
    std::string err;
    REQUIRE_FALSE(a.loadFrom(path, testCodec(), err));
    REQUIRE_FALSE(err.empty());
    REQUIRE(a.artwork.layerCount() == 2);
    std::filesystem::remove(path);
}
