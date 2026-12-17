// Save As: the settings a save needs (JPEG quality, BMP type), the rules about which names a
// picture is written to, the file type lists, and the flow that asks for the options after the
// file was picked (state/save_commands.hpp). No liteui: with no worker pool a save runs before
// the call returns, so the whole flow is checked here. Uses helpers of cases/bmp.inc (Bytes).

namespace
{
std::string saReadAll(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

// An AppState writing through the real BMP/GIF/TIFF codec over the fake PNG/JPEG one, so a saved
// BMP can be read back for its depth.
struct SaveRig
{
    FakeCodec base;
    BuiltinFormatsCodec codec{base};
    AppState state;
    SaveRig() { state.ports.useImageCodec(&codec); }
};

unsigned saBitsOf(const std::string& bmpFile) // the bits a pixel of a BMP file written to disk
{
    const Bytes b(bmpFile.begin(), bmpFile.end());
    return bmp::le16(b, 28);
}
} // namespace

// ---- The settings -------------------------------------------------------------------------------

TEST_CASE("SaveSettings: defaults, and always values a codec can take", "[saveas][settings]")
{
    const SaveSettings s;
    REQUIRE(s.jpegQuality == 90);
    REQUIRE(s.bmpFormat == ImageFormat::Bmp24);
    REQUIRE(s.quality() == 90);
    REQUIRE(s.bmp() == ImageFormat::Bmp24);

    for (int q : {-1000, -1, 0})
        REQUIRE(SaveSettings{q, ImageFormat::Bmp24}.quality() == 1);
    for (int q : {101, 255, 100000})
        REQUIRE(SaveSettings{q, ImageFormat::Bmp24}.quality() == 100);
    REQUIRE(SaveSettings{1, ImageFormat::Bmp24}.quality() == 1);
    REQUIRE(SaveSettings{100, ImageFormat::Bmp24}.quality() == 100);
    // A format that is not a BMP type falls back to 24 bits.
    for (ImageFormat f : {ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Gif, ImageFormat::Tiff})
        REQUIRE(SaveSettings{90, f}.bmp() == ImageFormat::Bmp24);
    for (ImageFormat f : {ImageFormat::Bmp1, ImageFormat::Bmp4, ImageFormat::Bmp8, ImageFormat::Bmp24})
        REQUIRE(SaveSettings{90, f}.bmp() == f);
    REQUIRE(SaveSettings{} == SaveSettings{});
    REQUIRE_FALSE(SaveSettings{} == SaveSettings{91, ImageFormat::Bmp24});
}

TEST_CASE("SaveSettings: a BMP name takes the chosen type, every other format stays", "[saveas][settings]")
{
    const SaveSettings eight{90, ImageFormat::Bmp8};
    REQUIRE(eight.resolve(ImageFormat::Bmp24) == ImageFormat::Bmp8); // what formatForPath says for .bmp
    REQUIRE(eight.resolve(ImageFormat::Png) == ImageFormat::Png);
    REQUIRE(eight.resolve(ImageFormat::Jpeg) == ImageFormat::Jpeg);
    REQUIRE(eight.resolve(ImageFormat::Gif) == ImageFormat::Gif);
    REQUIRE(eight.resolve(ImageFormat::Tiff) == ImageFormat::Tiff);
    REQUIRE(std::string(bmpTypeName(ImageFormat::Bmp1)) == "Monochrome");
    REQUIRE(std::string(bmpTypeName(ImageFormat::Bmp4)) == "16 colors");
    REQUIRE(std::string(bmpTypeName(ImageFormat::Bmp8)) == "256 colors");
    REQUIRE(std::string(bmpTypeName(ImageFormat::Bmp24)) == "24-bit");
}

TEST_CASE("The quality slider maps exactly to 1..100 and always gives a valid quality", "[saveas][settings]")
{
    for (int q = 1; q <= 100; ++q)
    {
        REQUIRE(sliderToQuality(qualityToSlider(q)) == q);
        REQUIRE(qualityToSlider(q) >= 0.0f);
        REQUIRE(qualityToSlider(q) <= 1.0f);
    }
    REQUIRE(qualityToSlider(1) == 0.0f);
    REQUIRE(qualityToSlider(100) == 1.0f);
    REQUIRE(qualityToSlider(-50) == 0.0f);
    REQUIRE(qualityToSlider(900) == 1.0f);
    REQUIRE(sliderToQuality(-3.0f) == 1);
    REQUIRE(sliderToQuality(7.0f) == 100);
    REQUIRE(sliderToQuality(std::numeric_limits<float>::quiet_NaN()) == 1);
    REQUIRE(sliderToQuality(std::numeric_limits<float>::infinity()) == 100);
    int last = 0;
    for (int i = 0; i <= 100; ++i) // never goes backwards
    {
        const int q = sliderToQuality(static_cast<float>(i) / 100.0f);
        REQUIRE(q >= last);
        last = q;
    }
}

// ---- Which names a picture is written to ------------------------------------------------------------

TEST_CASE("canSaveTo: only the extensions of the formats we write, in any case", "[saveas][path]")
{
    for (const char* name : {"a.png", "A.PNG", "/x/y/pic.jpg", "pic.JPEG", "a.bmp", "a.Dib", "a.gif", "a.TIF", "a.tiff", "C:\\x\\a.png"})
        REQUIRE(imagefile::canSaveTo(name));
    for (const char* name : {"", "photo", "photo.dat", "drawing.litepaint", "a.png.bak", "a.pn", "png", "a.png ", "archive.zip", "a.webp"})
        REQUIRE_FALSE(imagefile::canSaveTo(name));
}

TEST_CASE("saveKindFor: a JPEG asks its quality, a BMP its type, everything else saves at once", "[saveas][path]")
{
    REQUIRE(imagefile::saveKindFor("a.jpg") == imagefile::SaveKind::Jpeg);
    REQUIRE(imagefile::saveKindFor("A.JPEG") == imagefile::SaveKind::Jpeg);
    REQUIRE(imagefile::saveKindFor("a.bmp") == imagefile::SaveKind::Bmp);
    REQUIRE(imagefile::saveKindFor("a.DIB") == imagefile::SaveKind::Bmp);
    for (const char* name : {"a.png", "a.gif", "a.tif", "a.tiff", "noext", "a.litepaint", ""})
        REQUIRE(imagefile::saveKindFor(name) == imagefile::SaveKind::Direct);
}

TEST_CASE("suggestedSaveName: the document's own name when we write it, a PNG name when not", "[saveas][path]")
{
    REQUIRE(imagefile::suggestedSaveName("") == "untitled.png");
    REQUIRE(imagefile::suggestedSaveName("/a/b/pic.jpg") == "pic.jpg");
    REQUIRE(imagefile::suggestedSaveName("C:\\a\\b\\scan.TIF") == "scan.TIF");
    REQUIRE(imagefile::suggestedSaveName("/a/drawing.litepaint") == "drawing.png"); // never offers the old name
    REQUIRE(imagefile::suggestedSaveName("C:\\a\\old.litepaint") == "old.png");
    REQUIRE(imagefile::suggestedSaveName("/a/photo.dat") == "photo.png");
    REQUIRE(imagefile::suggestedSaveName("/a/noext") == "noext.png");
    REQUIRE(imagefile::suggestedSaveName("/a/archive.tar.gz") == "archive.tar.png");
    REQUIRE(imagefile::suggestedSaveName("/a/") == "untitled.png"); // a folder, no name
    for (const char* p : {"", "/a/x.litepaint", "x.dat", "x.png", ".litepaint", "/a/.hidden"})
        REQUIRE(imagefile::canSaveTo(imagefile::suggestedSaveName(p))); // what is offered can always be saved over
}

TEST_CASE("The file type lists match the formats that are really read and written", "[saveas][filetypes]")
{
    const std::vector<FileType> save = saveFileTypes(), open = openFileTypes();
    REQUIRE_FALSE(save.empty());
    REQUIRE(open.front().name == "All pictures");
    auto extensions = [](const std::string& pattern)
    {
        std::vector<std::string> out;
        std::stringstream in(pattern);
        for (std::string item; std::getline(in, item, ';');)
        {
            REQUIRE(item.size() > 2);
            REQUIRE(item.substr(0, 2) == "*.");
            out.push_back(item.substr(1)); // ".png"
        }
        return out;
    };
    std::set<std::string> offered;
    for (const FileType& t : save)
    {
        REQUIRE_FALSE(t.name.empty());
        for (const std::string& ext : extensions(t.pattern))
        {
            offered.insert(ext);
            REQUIRE(imagefile::canSaveTo("x" + ext)); // every offered type is one we write
        }
    }
    // The other way: every name we write is offered, and the first type is the default extension.
    for (const char* ext : {".png", ".jpg", ".jpeg", ".bmp", ".dib", ".gif", ".tif", ".tiff"})
        REQUIRE(offered.contains(ext));
    REQUIRE("." + std::string(kDefaultSaveExtension) == extensions(save.front().pattern).front());
    // Each type's extensions give that type's format.
    REQUIRE(imagefile::formatForPath("a" + extensions(save[0].pattern)[0]) == ImageFormat::Png);
    REQUIRE(imagefile::formatForPath("a.jpg") == ImageFormat::Jpeg);
    REQUIRE(isBmp(imagefile::formatForPath("a.bmp")));
    REQUIRE(imagefile::formatForPath("a.gif") == ImageFormat::Gif);
    REQUIRE(imagefile::formatForPath("a.tif") == ImageFormat::Tiff);
    // Open lists every type we write, and the old strokes file, in "All pictures".
    const std::vector<std::string> all = extensions(open.front().pattern);
    for (const std::string& ext : offered)
        REQUIRE(std::find(all.begin(), all.end(), ext) != all.end());
    REQUIRE(std::find(all.begin(), all.end(), ".litepaint") != all.end());
    for (const FileType& t : open)
    {
        REQUIRE_FALSE(t.name.empty());
        for (const std::string& ext : extensions(t.pattern))
            REQUIRE(std::find(all.begin(), all.end(), ext) != all.end()); // nothing lists a type All pictures lacks
    }
}

// ---- Writing with the settings ----------------------------------------------------------------------------

TEST_CASE("imagefile save: the JPEG quality reaches the codec, clamped, and only for JPEG", "[saveas][settings]")
{
    FakeCodec codec;
    Bitmap b(8, 8, Rgba8{255, 255, 255, 255});
    const std::string path = tempPath("paint_test_sa_quality.jpg");
    std::string error;
    REQUIRE(imagefile::save(b, path, codec, SaveSettings{37, ImageFormat::Bmp24}, error));
    REQUIRE(codec.lastQuality == 37);
    REQUIRE(imagefile::save(b, path, codec, SaveSettings{5000, ImageFormat::Bmp24}, error));
    REQUIRE(codec.lastQuality == 100);
    REQUIRE(imagefile::save(b, path, codec, SaveSettings{-8, ImageFormat::Bmp24}, error));
    REQUIRE(codec.lastQuality == 1);
    REQUIRE(imagefile::save(b, path, codec, error)); // the short form: the default
    REQUIRE(codec.lastQuality == 90);
    std::filesystem::remove(path);
}

TEST_CASE("imagefile save: a .bmp name is written at the chosen BMP type", "[saveas][settings]")
{
    FakeCodec base;
    const BuiltinFormatsCodec codec(base);
    Bitmap b(9, 5, Rgba8{200, 30, 90, 255});
    const std::string path = tempPath("paint_test_sa_bmptype.bmp");
    std::string error;
    struct Case { ImageFormat format; unsigned bits; };
    for (const Case c : {Case{ImageFormat::Bmp1, 1}, Case{ImageFormat::Bmp4, 4}, Case{ImageFormat::Bmp8, 8}, Case{ImageFormat::Bmp24, 24}})
    {
        REQUIRE(imagefile::save(b, path, codec, SaveSettings{90, c.format}, error));
        REQUIRE(saBitsOf(saReadAll(path)) == c.bits);
    }
    REQUIRE(imagefile::save(b, path, codec, SaveSettings{90, ImageFormat::Png}, error)); // not a BMP type: 24 bits
    REQUIRE(saBitsOf(saReadAll(path)) == 24);
    REQUIRE(imagefile::save(b, path, codec, error));
    REQUIRE(saBitsOf(saReadAll(path)) == 24);
    std::filesystem::remove(path);
}

// ---- The flow ----------------------------------------------------------------------------------------------

TEST_CASE("Save As: a PNG, a GIF or a TIFF is written at once, without the options", "[saveas][flow]")
{
    for (const char* name : {"paint_test_sa_direct.png", "paint_test_sa_direct.gif", "paint_test_sa_direct.tif"})
    {
        SaveRig r;
        drawOneStroke(r.state);
        const std::string path = tempPath(name);
        std::filesystem::remove(path);
        REQUIRE(beginSave(r.state, path));
        INFO(name);
        REQUIRE(std::filesystem::exists(path));
        REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
        REQUIRE_FALSE(r.state.pendingSave.has_value());
        REQUIRE_FALSE(r.state.dirty());
        REQUIRE(r.state.currentPath == path);
        std::filesystem::remove(path);
    }
}

TEST_CASE("Save As: a JPEG waits for its quality, then writes it and remembers it for Ctrl+S", "[saveas][flow]")
{
    SaveRig r;
    drawOneStroke(r.state);
    const std::string path = tempPath("paint_test_sa_flow.jpg");
    std::filesystem::remove(path);
    JobResult result = JobResult::Failed;
    bool called = false;
    REQUIRE(beginSave(r.state, path, [&](JobResult x) { called = true; result = x; }));
    // Nothing is written yet; the dialog is open with the path waiting.
    REQUIRE_FALSE(std::filesystem::exists(path));
    REQUIRE(r.state.overlays().isOpen(Overlay::SaveOptions));
    REQUIRE(r.state.overlays().dialogOpen()); // the file shortcuts wait
    REQUIRE(r.state.pendingSave.has_value());
    REQUIRE(must(r.state.pendingSave).path == path);
    REQUIRE(must(r.state.pendingSave).kind == imagefile::SaveKind::Jpeg);
    REQUIRE(must(r.state.pendingSave).draft == SaveSettings{});
    REQUIRE(r.state.dirty());
    REQUIRE_FALSE(called);

    REQUIRE(confirmSaveOptions(r.state, SaveSettings{55, ImageFormat::Bmp24}));
    REQUIRE(std::filesystem::exists(path));
    REQUIRE(r.base.lastQuality == 55);
    REQUIRE(called);
    REQUIRE(result == JobResult::Ok);
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
    REQUIRE_FALSE(r.state.pendingSave.has_value());
    REQUIRE(r.state.saveSettings.jpegQuality == 55); // remembered
    REQUIRE_FALSE(r.state.dirty());
    REQUIRE(r.state.currentPath == path);

    // Ctrl+S: no dialog, the same quality.
    drawOneStroke(r.state);
    r.base.lastQuality = 0;
    REQUIRE(saveToCurrentAsync(r.state));
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
    REQUIRE(r.base.lastQuality == 55);
    // The next Save As starts from the last answer.
    REQUIRE(beginSave(r.state, tempPath("paint_test_sa_flow2.jpg")));
    REQUIRE(must(r.state.pendingSave).draft.jpegQuality == 55);
    cancelSaveOptions(r.state);
    std::filesystem::remove(path);
}

TEST_CASE("Save As: a BMP waits for its type, writes it, and Ctrl+S keeps it", "[saveas][flow]")
{
    SaveRig r;
    drawOneStroke(r.state);
    const std::string path = tempPath("paint_test_sa_flowbmp.bmp");
    std::filesystem::remove(path);
    REQUIRE(beginSave(r.state, path));
    REQUIRE_FALSE(std::filesystem::exists(path));
    REQUIRE(must(r.state.pendingSave).kind == imagefile::SaveKind::Bmp);
    REQUIRE(confirmSaveOptions(r.state, SaveSettings{90, ImageFormat::Bmp4}));
    REQUIRE(saBitsOf(saReadAll(path)) == 4);
    REQUIRE(r.state.saveSettings.bmpFormat == ImageFormat::Bmp4);
    drawOneStroke(r.state);
    REQUIRE(saveToCurrentAsync(r.state));
    REQUIRE(saBitsOf(saReadAll(path)) == 4);
    // A .dib name is a BMP too.
    REQUIRE(beginSave(r.state, tempPath("paint_test_sa_flowbmp.dib")));
    REQUIRE(must(r.state.pendingSave).kind == imagefile::SaveKind::Bmp);
    cancelSaveOptions(r.state);
    std::filesystem::remove(path);
}

TEST_CASE("Save As: cancelling the options writes nothing and does not call back", "[saveas][flow]")
{
    SaveRig r;
    drawOneStroke(r.state);
    const std::string path = tempPath("paint_test_sa_cancel.jpg");
    std::filesystem::remove(path);
    bool called = false;
    REQUIRE(beginSave(r.state, path, [&](JobResult) { called = true; }));
    cancelSaveOptions(r.state);
    REQUIRE_FALSE(std::filesystem::exists(path));
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
    REQUIRE_FALSE(r.state.pendingSave.has_value());
    REQUIRE_FALSE(called);
    REQUIRE(r.state.dirty());           // still unsaved
    REQUIRE(r.state.currentPath.empty()); // and still without a path
    REQUIRE(r.state.saveSettings == SaveSettings{}); // nothing remembered

    // Escape does the same.
    REQUIRE(beginSave(r.state, path, [&](JobResult) { called = true; }));
    REQUIRE(r.state.dismissTopOverlay());
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
    REQUIRE_FALSE(r.state.pendingSave.has_value());
    REQUIRE_FALSE(called);
    REQUIRE_FALSE(std::filesystem::exists(path));
    // Answering a save that is no longer waiting does nothing.
    REQUIRE_FALSE(confirmSaveOptions(r.state, SaveSettings{10, ImageFormat::Bmp1}));
    REQUIRE_FALSE(std::filesystem::exists(path));
    REQUIRE(r.state.saveSettings == SaveSettings{});
}

TEST_CASE("Save As: the answer is kept inside what a codec can take", "[saveas][flow]")
{
    SaveRig r;
    drawOneStroke(r.state);
    const std::string path = tempPath("paint_test_sa_junk.jpg");
    REQUIRE(beginSave(r.state, path));
    REQUIRE(confirmSaveOptions(r.state, SaveSettings{9999, ImageFormat::Png}));
    REQUIRE(r.base.lastQuality == 100);
    REQUIRE(r.state.saveSettings.jpegQuality == 100);
    REQUIRE(r.state.saveSettings.bmpFormat == ImageFormat::Bmp24); // not a BMP type: replaced
    REQUIRE(beginSave(r.state, path));
    REQUIRE(confirmSaveOptions(r.state, SaveSettings{-4, ImageFormat::Bmp8}));
    REQUIRE(r.base.lastQuality == 1);
    REQUIRE(r.state.saveSettings.jpegQuality == 1);
    std::filesystem::remove(path);
}

TEST_CASE("Save As over the \"Save changes?\" question: cancelling the options keeps the question", "[saveas][flow]")
{
    SaveRig r;
    drawOneStroke(r.state);
    bool ran = false;
    r.state.guard([&] { ran = true; }); // unsaved work: the question comes up
    REQUIRE(r.state.overlays().isOpen(Overlay::ConfirmSave));

    // The question's Save, for a document with no path and a JPEG name.
    const std::string path = tempPath("paint_test_sa_over.jpg");
    std::filesystem::remove(path);
    REQUIRE(beginSave(r.state, path, [&](JobResult x) { if (x == JobResult::Ok) r.state.proceed(); }));
    REQUIRE(r.state.overlays().top() == Overlay::SaveOptions); // shown over the question
    REQUIRE(r.state.overlays().isOpen(Overlay::ConfirmSave));

    REQUIRE(r.state.dismissTopOverlay()); // Escape: the options go, the question stays
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
    REQUIRE(r.state.overlays().isOpen(Overlay::ConfirmSave));
    REQUIRE(r.state.askingToSave());
    REQUIRE_FALSE(ran);

    // Try again and answer: the file is written, and then the waiting action goes on.
    REQUIRE(beginSave(r.state, path, [&](JobResult x) { if (x == JobResult::Ok) r.state.proceed(); }));
    REQUIRE(confirmSaveOptions(r.state, SaveSettings{70, ImageFormat::Bmp24}));
    REQUIRE(std::filesystem::exists(path));
    REQUIRE(ran);
    REQUIRE_FALSE(r.state.askingToSave());
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::ConfirmSave));
    std::filesystem::remove(path);
}

TEST_CASE("Save As: a new request drops a save that still waits for its options", "[saveas][flow]")
{
    SaveRig r;
    drawOneStroke(r.state);
    REQUIRE(beginSave(r.state, tempPath("paint_test_sa_drop.jpg")));
    REQUIRE(r.state.pendingSave.has_value());
    r.state.guard([] {}); // e.g. the window is being closed: the last request wins
    REQUIRE_FALSE(r.state.pendingSave.has_value());
    REQUIRE_FALSE(r.state.overlays().isOpen(Overlay::SaveOptions));
    r.state.cancelPending();
}

// ---- Save never writes into a file of another kind ---------------------------------------------------------------

TEST_CASE("Ctrl+S on a document opened from an old .litepaint file does not overwrite it", "[saveas][path]")
{
    SaveRig r;
    const std::string old = tempPath("paint_test_sa_old.litepaint");
    const std::string oldText = "LITEPAINT3\n100 60\n1\n0 255 0 0 255 9 2\n10.5 30.5\n90.5 30.5\n";
    std::ofstream(old, std::ios::binary) << oldText; // binary: Windows would turn each \n into \r\n, and the test compares bytes
    REQUIRE(r.state.openFile(old));
    REQUIRE(r.state.currentPath == old);
    REQUIRE_FALSE(r.state.hasSavePath()); // a file we do not write
    drawOneStroke(r.state);
    REQUIRE_FALSE(r.state.saveToCurrent());   // the caller must ask where
    REQUIRE_FALSE(saveToCurrentAsync(r.state));
    REQUIRE(saReadAll(old) == oldText);       // untouched
    // Save As offers a PNG next to it, and once saved the document has a path we can save to.
    REQUIRE(imagefile::suggestedSaveName(r.state.currentPath) == "paint_test_sa_old.png");
    const std::string fresh = tempPath("paint_test_sa_old.png");
    REQUIRE(beginSave(r.state, fresh));
    REQUIRE(r.state.hasSavePath());
    REQUIRE(saveToCurrentAsync(r.state));
    REQUIRE(saReadAll(old) == oldText);
    std::filesystem::remove(old);
    std::filesystem::remove(fresh);
}

TEST_CASE("Ctrl+S saves over any file we write: a PNG, a JPEG, a BMP", "[saveas][path]")
{
    for (const char* name : {"paint_test_sa_cs.png", "paint_test_sa_cs.jpg", "paint_test_sa_cs.bmp", "paint_test_sa_cs.gif", "paint_test_sa_cs.tiff"})
    {
        SaveRig r;
        drawOneStroke(r.state);
        const std::string path = tempPath(name);
        REQUIRE(r.state.saveFile(path));
        INFO(name);
        REQUIRE(r.state.hasSavePath());
        drawOneStroke(r.state);
        REQUIRE(r.state.saveToCurrent());
        REQUIRE_FALSE(r.state.dirty());
        std::filesystem::remove(path);
    }
    SaveRig fresh; // a document with no path at all
    REQUIRE_FALSE(fresh.state.hasSavePath());
    REQUIRE_FALSE(fresh.state.saveToCurrent());
}
