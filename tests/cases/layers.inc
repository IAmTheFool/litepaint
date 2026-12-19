
// Layers: the Page and its layers, the compositor, the layer operations
// and their undo, and how the whole-picture commands and the tools treat layers.
// Headers: core/document/layer.hpp, composite.hpp, layer_commands.hpp, layer_ops.hpp, artwork.hpp,
// history.hpp, page_transform.hpp, state/tool_actions.hpp.

#include "core/document/composite.hpp"
#include "core/document/layer_ops.hpp"
#include "state/layer_commands.hpp"

namespace
{
const Rgba8 kEmptyPx{0, 0, 0, 0};
const Rgba8 kRedPx{200, 30, 30, 255};
const Rgba8 kBluePx{20, 40, 220, 255};

// One pixel written as one undo step, on whichever layer is active.
void paintPixel(Artwork& art, int x, int y, Rgba8 c)
{
    art.beginEdit();
    const IRect r{x, y, x + 1, y + 1};
    art.touch(r);
    art.pixels().at(x, y) = c;
    art.changed(r);
    art.commitEdit();
}

// A 20 x 20 picture with a red pixel on the (white) bottom layer at (2, 2).
Artwork twoLayers()
{
    Artwork art(20, 20);
    paintPixel(art, 2, 2, kRedPx);
    layerops::addLayer(art);
    return art;
}

struct LayerRig
{
    AppState state;
    PointerInfo info;
    LayerRig() { state.newDocument(30, 30); }
    Artwork& art() { return state.artwork; }
    void drag(ToolId id, Point a, Point b)
    {
        state.activeTool = id;
        Tool& t = state.tools.get(id);
        ToolContext c = state.toolContext(info.button);
        t.pointerDown(c, a, info);
        t.pointerMove(c, b, info);
        t.pointerUp(c, b, info);
        state.applyToolRequests();
    }
};
} // namespace

TEST_CASE("A new picture has one layer, and the picture as seen is that layer exactly", "[layers]")
{
    Artwork art(20, 10);
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.activeLayer() == 0);
    REQUIRE(art.layers().front().name == "Background");
    REQUIRE(art.flat() == art.bitmap());
    art.clear(kEmptyPx);
    art.beginEdit();
    art.touch(IRect{0, 0, 1, 1});
    art.pixels().at(0, 0) = Rgba8{9, 8, 7, 0}; // a color under alpha 0 is kept as it is
    art.changed(IRect{0, 0, 1, 1});
    art.commitEdit();
    REQUIRE(art.flat() == art.bitmap());
    REQUIRE(art.flatAt(0, 0) == Rgba8{9, 8, 7, 0});
}

TEST_CASE("Add Layer makes a transparent layer above the active one and activates it", "[layers]")
{
    Artwork art(20, 20);
    const unsigned rev = art.revision();
    REQUIRE(layerops::addLayer(art));
    REQUIRE(art.layerCount() == 2);
    REQUIRE(art.activeLayer() == 1);
    REQUIRE(art.layers()[1].name == "Layer 2");
    REQUIRE(art.bitmap().uniform() == std::optional<Rgba8>{kEmptyPx});
    REQUIRE(art.revision() != rev);
    REQUIRE(art.flat() == Bitmap(20, 20, kPageColor)); // it shows nothing yet
    REQUIRE(art.undo());
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.activeLayer() == 0);
    REQUIRE(art.redo());
    REQUIRE(art.layerCount() == 2);
    REQUIRE(art.activeLayer() == 1);
}

TEST_CASE("A layer is added above the active one, not always on top", "[layers]")
{
    Artwork art(10, 10);
    layerops::addLayer(art);
    layerops::addLayer(art);
    REQUIRE(art.setActiveLayer(0));
    layerops::addLayer(art);
    REQUIRE(art.layerCount() == 4);
    REQUIRE(art.activeLayer() == 1);
    REQUIRE(art.layers()[1].name == "Layer 4"); // the lowest number nobody has
    REQUIRE(art.layers()[2].name == "Layer 2");
}

TEST_CASE("Painting goes to the active layer only and the picture shows the top", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    REQUIRE(art.layers()[1].bitmap.at(5, 5) == kBluePx);
    REQUIRE(art.layers()[0].bitmap.at(5, 5) == kPageColor);
    REQUIRE(art.flatAt(5, 5) == kBluePx);
    REQUIRE(art.flatAt(2, 2) == kRedPx); // the layer below shows through the empty one
    paintPixel(art, 2, 2, kBluePx);
    REQUIRE(art.flatAt(2, 2) == kBluePx);
    REQUIRE(art.layers()[0].bitmap.at(2, 2) == kRedPx);
}

TEST_CASE("Undo and redo of a stroke land on the layer it was made on", "[layers][history]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx); // on layer 1
    REQUIRE(art.setActiveLayer(0));
    REQUIRE(art.undo());
    REQUIRE(art.layers()[1].bitmap.at(5, 5) == kEmptyPx);
    REQUIRE(art.layers()[0].bitmap.at(5, 5) == kPageColor);
    REQUIRE(art.redo());
    REQUIRE(art.layers()[1].bitmap.at(5, 5) == kBluePx);
    REQUIRE(art.layers()[0].bitmap.at(5, 5) == kPageColor);
}

TEST_CASE("Picking a layer is not an edit: no revision, no undo step", "[layers]")
{
    Artwork art = twoLayers();
    const unsigned rev = art.revision();
    const std::size_t steps = art.history().undoSteps();
    const unsigned lrev = art.layersRevision();
    REQUIRE(art.setActiveLayer(0));
    REQUIRE(art.revision() == rev);
    REQUIRE(art.history().undoSteps() == steps);
    REQUIRE(art.layersRevision() != lrev);
    REQUIRE_FALSE(art.setActiveLayer(5));
    REQUIRE(art.activeLayer() == 0);
}

TEST_CASE("Hiding a layer takes it out of the picture and is one undo step", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    REQUIRE(layerops::setLayerVisible(art, 1, false));
    REQUIRE(art.flatAt(5, 5) == kPageColor);
    REQUIRE_FALSE(layerops::setLayerVisible(art, 1, false)); // already hidden: nothing recorded
    REQUIRE(art.undo());
    REQUIRE(art.layers()[1].visible);
    REQUIRE(art.flatAt(5, 5) == kBluePx);
    REQUIRE(art.redo());
    REQUIRE(art.flatAt(5, 5) == kPageColor);
}

TEST_CASE("A layer's opacity scales its alpha before it is painted over the layers below", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    REQUIRE(layerops::setLayerOpacity(art, 1, 128));
    const Rgba8 expected = raster::over(kPageColor, Rgba8{kBluePx.r, kBluePx.g, kBluePx.b, raster::mul255(255, 128)});
    REQUIRE(art.flatAt(5, 5) == expected);
    REQUIRE(art.flatRegion(IRect{5, 5, 6, 6}).at(0, 0) == expected);
    REQUIRE(art.flat().at(5, 5) == expected);
    REQUIRE(art.flatAt(6, 6) == kPageColor); // a transparent pixel adds nothing
    REQUIRE(layerops::setLayerOpacity(art, 1, 0));
    REQUIRE(art.flatAt(5, 5) == kPageColor);
    REQUIRE(art.undo());
    REQUIRE(art.layers()[1].opacity == 128);
}

TEST_CASE("Rename keeps a name within the limit and never empty", "[layers]")
{
    Artwork art = twoLayers();
    REQUIRE(layerops::renameLayer(art, 1, "Sky"));
    REQUIRE(art.layers()[1].name == "Sky");
    REQUIRE_FALSE(layerops::renameLayer(art, 1, "Sky"));
    REQUIRE_FALSE(layerops::renameLayer(art, 1, "")); // empty keeps the old name: nothing changes
    REQUIRE(art.layers()[1].name == "Sky");
    REQUIRE(layerops::renameLayer(art, 1, std::string(200, 'x')));
    REQUIRE(art.layers()[1].name.size() == layerops::kMaxNameLength);
    REQUIRE(art.undo());
    REQUIRE(art.layers()[1].name == "Sky");
}

TEST_CASE("Move Layer reorders the stack, the layer stays active, and undo puts it back", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 2, 2, kBluePx); // blue over red, on top
    REQUIRE(art.flatAt(2, 2) == kBluePx);
    REQUIRE(layerops::moveLayer(art, 1, 0));
    REQUIRE(art.activeLayer() == 0);
    REQUIRE(art.layers()[0].bitmap.at(2, 2) == kBluePx);
    REQUIRE(art.flatAt(2, 2) == kRedPx); // the opaque layer that held the red pixel is on top now
    REQUIRE_FALSE(layerops::moveLayer(art, 0, 0));
    REQUIRE_FALSE(layerops::moveLayer(art, 9, 0));
    REQUIRE(art.undo());
    REQUIRE(art.activeLayer() == 1);
    REQUIRE(art.flatAt(2, 2) == kBluePx);
    REQUIRE(art.redo());
    REQUIRE(art.layers()[0].bitmap.at(2, 2) == kBluePx);
}

TEST_CASE("Delete Layer removes it, activates the one below, and undo brings its pixels back", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    const Bitmap onLayer = art.layers()[1].bitmap;
    REQUIRE(layerops::deleteLayer(art, 1));
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.activeLayer() == 0);
    REQUIRE(art.flatAt(5, 5) == kPageColor);
    REQUIRE(art.history().undoBytes() >= onLayer.byteSize()); // the layer it holds counts against the budget
    REQUIRE(art.undo());
    REQUIRE(art.layerCount() == 2);
    REQUIRE(art.activeLayer() == 1);
    REQUIRE(art.layers()[1].bitmap == onLayer);
    REQUIRE(art.redo());
    REQUIRE(art.layerCount() == 1);
}

TEST_CASE("The last layer cannot be deleted", "[layers]")
{
    Artwork art(10, 10);
    const std::size_t steps = art.history().undoSteps();
    REQUIRE_FALSE(layerops::deleteLayer(art, 0));
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.history().undoSteps() == steps);
}

TEST_CASE("Duplicate Layer copies the pixels and the look right above the original", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    layerops::setLayerOpacity(art, 1, 100);
    REQUIRE(layerops::duplicateLayer(art));
    REQUIRE(art.layerCount() == 3);
    REQUIRE(art.activeLayer() == 2);
    REQUIRE(art.layers()[2].bitmap == art.layers()[1].bitmap);
    REQUIRE(art.layers()[2].opacity == 100);
    REQUIRE(art.layers()[2].name == "Layer 2 copy");
    REQUIRE(art.undo());
    REQUIRE(art.layerCount() == 2);
}

TEST_CASE("Merge Down paints the layer onto the one below, and the picture does not change", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    paintPixel(art, 2, 2, kBluePx);
    layerops::setLayerOpacity(art, 1, 128);
    const Bitmap before = art.flat();
    REQUIRE(layerops::mergeLayerDown(art, 1));
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.activeLayer() == 0);
    REQUIRE(art.flat() == before); // an opaque lower layer: merging changes nothing you can see
    REQUIRE(art.layers()[0].bitmap == before);
    REQUIRE(art.undo());
    REQUIRE(art.layerCount() == 2);
    REQUIRE(art.layers()[0].bitmap.at(5, 5) == kPageColor);
    REQUIRE(art.layers()[1].bitmap.at(5, 5) == kBluePx);
    REQUIRE(art.layers()[1].opacity == 128);
    REQUIRE(art.flat() == before);
    REQUIRE(art.redo());
    REQUIRE(art.layers()[0].bitmap == before);
}

TEST_CASE("Merge Down of a hidden layer drops it without painting it; the bottom layer cannot merge", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    layerops::setLayerVisible(art, 1, false);
    REQUIRE(layerops::mergeLayerDown(art, 1));
    REQUIRE(art.bitmap().at(5, 5) == kPageColor);
    REQUIRE_FALSE(layerops::mergeLayerDown(art, 0));
    REQUIRE_FALSE(layerops::mergeLayerDown(art, 3));
}

TEST_CASE("Flatten makes one layer of what is visible and undo restores every layer", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    layerops::addLayer(art);
    paintPixel(art, 7, 7, kRedPx);
    layerops::setLayerVisible(art, 2, false);
    layerops::setLayerOpacity(art, 1, 128);
    const Bitmap seen = art.flat();
    const std::size_t steps = art.history().undoSteps();
    REQUIRE(layerops::flattenLayers(art));
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.activeLayer() == 0);
    REQUIRE(art.layers()[0].name == "Background");
    REQUIRE(art.bitmap() == seen);
    REQUIRE(art.history().undoSteps() == steps + 1);
    REQUIRE(art.undo());
    REQUIRE(art.layerCount() == 3);
    REQUIRE(art.activeLayer() == 2);
    REQUIRE_FALSE(art.layers()[2].visible);
    REQUIRE(art.layers()[2].bitmap.at(7, 7) == kRedPx);
    REQUIRE(art.layers()[1].opacity == 128);
    REQUIRE(art.flat() == seen);
    REQUIRE(layerops::flattenLayers(art)); // redo-able by hand: flattening again works
    REQUIRE(art.layerCount() == 1);
    REQUIRE_FALSE(layerops::flattenLayers(art)); // one layer: nothing to do
}

TEST_CASE("There is a limit to the layers, and it is reported not thrown", "[layers]")
{
    Artwork art(4, 4);
    while (art.layerCount() < kMaxLayers)
        REQUIRE(layerops::addLayer(art));
    REQUIRE_FALSE(layerops::addLayer(art));
    REQUIRE_FALSE(layerops::duplicateLayer(art));
    REQUIRE(art.layerCount() == kMaxLayers);
}

TEST_CASE("An edit left open is committed before a layer operation", "[layers][history]")
{
    Artwork art(10, 10);
    art.beginEdit();
    art.touch(IRect{1, 1, 2, 2});
    art.pixels().at(1, 1) = kRedPx;
    art.changed(IRect{1, 1, 2, 2});
    REQUIRE(layerops::addLayer(art));
    REQUIRE(art.history().undoSteps() == 2); // the stroke, then the layer
    REQUIRE(art.undo());
    REQUIRE(art.undo());
    REQUIRE(art.bitmap().at(1, 1) == kPageColor);
}

TEST_CASE("Every layer operation reports the whole picture as changed", "[layers][changed]")
{
    Artwork art = twoLayers();
    art.takeChanged();
    layerops::setLayerVisible(art, 1, false);
    const ChangedRegion c = art.takeChanged();
    REQUIRE((c.all() || c.bounds() == art.bitmap().bounds()));
}

TEST_CASE("A turn, a flip and a resize reach every layer, as one step", "[layers][image]")
{
    Artwork art(30, 20);
    paintPixel(art, 0, 0, kRedPx);
    layerops::addLayer(art);
    paintPixel(art, 29, 0, kBluePx);
    REQUIRE(transformPage(art, Transform::RotateRight));
    REQUIRE(art.width() == 20);
    REQUIRE(art.height() == 30);
    for (const Layer& l : art.layers())
    {
        REQUIRE(l.bitmap.width() == 20);
        REQUIRE(l.bitmap.height() == 30);
    }
    REQUIRE(art.layers()[1].bitmap.at(19, 29) == kBluePx); // the corner went where a turn sends it
    REQUIRE(art.layerCount() == 2);
    REQUIRE(art.undo());
    REQUIRE(art.width() == 30);
    REQUIRE(art.layers()[1].bitmap.at(29, 0) == kBluePx);
    REQUIRE(art.layers()[0].bitmap.at(0, 0) == kRedPx);
    REQUIRE(transformPage(art, Transform::FlipHorizontal)); // same size, several layers
    REQUIRE(art.layers()[1].bitmap.at(0, 0) == kBluePx);
    REQUIRE(art.layers()[0].bitmap.at(29, 0) == kRedPx);
    REQUIRE(art.undo());
    REQUIRE(art.layers()[1].bitmap.at(29, 0) == kBluePx);
}

TEST_CASE("mapLayers refuses results that do not fit and changes nothing", "[layers]")
{
    Artwork art = twoLayers();
    const unsigned rev = art.revision();
    REQUIRE_FALSE(art.mapLayers([](const Bitmap& b, std::size_t i) { return i == 0 ? b : Bitmap(3, 3, kEmptyPx); }));
    REQUIRE_FALSE(art.mapLayers([](const Bitmap&, std::size_t) { return Bitmap(); }));
    REQUIRE_FALSE(art.mapLayers([](const Bitmap& b, std::size_t) { return b; })); // all the same: not a step
    REQUIRE(art.revision() == rev);
    REQUIRE(art.width() == 20);
}

TEST_CASE("New and Open start again with one layer", "[layers]")
{
    Artwork art = twoLayers();
    art.reset(8, 8);
    REQUIRE(art.layerCount() == 1);
    REQUIRE(art.activeLayer() == 0);
    REQUIRE_FALSE(art.canUndo());
    Artwork b = twoLayers();
    b.setBitmap(Bitmap(5, 5, kRedPx));
    REQUIRE(b.layerCount() == 1);
    REQUIRE(b.bitmap() == Bitmap(5, 5, kRedPx));
}

TEST_CASE("A snapshot holds the picture as seen, and the layers when asked", "[layers]")
{
    Artwork art = twoLayers();
    paintPixel(art, 5, 5, kBluePx);
    const ArtworkSnapshot plain = art.snapshot();
    REQUIRE(plain.bitmap == art.flat());
    REQUIRE(plain.layers.empty());
    const ArtworkSnapshot full = art.snapshot(true);
    REQUIRE(full.layers.size() == 2);
    REQUIRE(full.layers[1].bitmap.at(5, 5) == kBluePx);
    paintPixel(art, 6, 6, kRedPx); // later edits do not reach the snapshot
    REQUIRE(full.layers[1].bitmap.at(6, 6) == kEmptyPx);
}

TEST_CASE("Saving writes the layers put together", "[layers][file]")
{
    AppState s;
    s.newDocument(12, 12);
    paintPixel(s.artwork, 3, 3, kRedPx);
    layerops::addLayer(s.artwork);
    paintPixel(s.artwork, 4, 4, kBluePx);
    const Bitmap seen = s.artwork.flat();
    REQUIRE(seen.at(3, 3) == kRedPx);
    REQUIRE(seen.at(4, 4) == kBluePx);
    REQUIRE(s.artwork.snapshot().bitmap == seen);
}

TEST_CASE("The picker reads what you see; Fill reads and paints the active layer", "[layers][tools]")
{
    LayerRig r;
    paintPixel(r.art(), 5, 5, kRedPx); // on the bottom layer
    layerops::addLayer(r.art());     // an empty layer on top
    r.state.colors.color1 = Rgba8{1, 2, 3, 255};
    r.drag(ToolId::Picker, {5.5f, 5.5f}, {5.5f, 5.5f});
    REQUIRE(r.state.colors.color1 == kRedPx); // from the layer below, through the empty one

    r.state.colors.color1 = kBluePx;
    r.drag(ToolId::Fill, {20.5f, 20.5f}, {20.5f, 20.5f});
    REQUIRE(r.art().layers()[1].bitmap.at(0, 0) == kBluePx); // the empty layer was all one region: filled
    REQUIRE(r.art().layers()[1].bitmap.at(29, 29) == kBluePx);
    REQUIRE(r.art().layers()[0].bitmap.at(0, 0) == kPageColor);
    REQUIRE(r.art().layers()[0].bitmap.at(5, 5) == kRedPx);
}

TEST_CASE("The eraser and Clear leave a transparent pixel on a layer above the bottom", "[layers][tools]")
{
    LayerRig r;
    r.state.colors.color2 = Rgba8{10, 200, 10, 255};
    layerops::addLayer(r.art());
    paintPixel(r.art(), 10, 5, kBluePx);
    r.drag(ToolId::Eraser, {5.5f, 5.5f}, {30.5f, 5.5f}); // the switch is off, yet a layer has no page color
    REQUIRE(r.art().bitmap().at(10, 5) == kEmptyPx);
    REQUIRE(r.art().layers()[0].bitmap.at(10, 5) == kPageColor);

    paintPixel(r.art(), 3, 3, kRedPx);
    r.state.clearCanvas();
    REQUIRE(r.art().bitmap().uniform() == std::optional<Rgba8>{kEmptyPx});
    REQUIRE(r.art().layers()[0].bitmap.at(3, 3) == kPageColor);

    REQUIRE(r.art().setActiveLayer(0)); // the bottom layer still erases to Color 2
    r.drag(ToolId::Eraser, {5.5f, 12.5f}, {30.5f, 12.5f});
    REQUIRE(r.art().bitmap().at(10, 12) == r.state.colors.color2);
}

TEST_CASE("Canvas size and Resize give new area as Color 2 below and transparent above", "[layers][image]")
{
    LayerRig r;
    r.state.colors.color2 = Rgba8{10, 200, 10, 255};
    layerops::addLayer(r.art());
    applyProperties(r.state, 40, 40, false);
    REQUIRE(r.art().width() == 40);
    REQUIRE(r.art().layers()[0].bitmap.at(35, 35) == r.state.colors.color2);
    REQUIRE(r.art().layers()[1].bitmap.at(35, 35) == kEmptyPx);
    REQUIRE(r.art().layers()[0].bitmap.at(5, 5) == kPageColor);
    REQUIRE(r.state.undo());
    REQUIRE(r.art().width() == 30);
    REQUIRE(r.art().layerCount() == 2);
}

TEST_CASE("Crop cuts every layer to the selection", "[layers][selection]")
{
    LayerRig r;
    paintPixel(r.art(), 6, 6, kRedPx);
    layerops::addLayer(r.art());
    paintPixel(r.art(), 7, 7, kBluePx);
    r.drag(ToolId::Select, {5.0f, 5.0f}, {15.0f, 15.0f});
    REQUIRE(canCrop(r.state));
    cropToSelection(r.state);
    REQUIRE(r.art().width() == 10);
    REQUIRE(r.art().height() == 10);
    REQUIRE(r.art().layerCount() == 2);
    REQUIRE(r.art().layers()[0].bitmap.at(1, 1) == kRedPx);
    REQUIRE(r.art().layers()[1].bitmap.at(2, 2) == kBluePx);
}

TEST_CASE("The layer commands finish a shape in progress first and keep Undo in order", "[layers][state]")
{
    LayerRig r;
    r.state.colors.color1 = kRedPx;
    r.state.activeTool = ToolId::Line;
    {
        Tool& t = r.state.tools.get(ToolId::Line);
        ToolContext c = r.state.toolContext(r.info.button);
        t.pointerDown(c, {2.5f, 2.5f}, r.info);
        t.pointerMove(c, {20.5f, 2.5f}, r.info);
        t.pointerUp(c, {20.5f, 2.5f}, r.info);
    }
    layercmd::add(r.state); // the line is committed to the layer it was drawn on, not the new one
    REQUIRE(r.art().layers()[0].bitmap.at(10, 2) == kRedPx);
    REQUIRE(r.art().layers()[1].bitmap.at(10, 2) == kEmptyPx);
    REQUIRE(r.state.undo());
    REQUIRE(r.art().layerCount() == 1);
    REQUIRE(r.state.undo());
    REQUIRE(r.art().bitmap().at(10, 2) == kPageColor);
}

TEST_CASE("The layer commands follow the rules of the panel: limits, merge, opacity in percent", "[layers][state]")
{
    LayerRig r;
    REQUIRE_FALSE(layercmd::canDelete(r.state));
    REQUIRE_FALSE(layercmd::canMergeDown(r.state));
    REQUIRE_FALSE(layercmd::canFlatten(r.state));
    layercmd::add(r.state);
    REQUIRE(layercmd::canDelete(r.state));
    REQUIRE(layercmd::canMergeDown(r.state));
    layercmd::setOpacityPercent(r.state, 1, 50);
    REQUIRE(r.art().layers()[1].opacity == 128);
    REQUIRE(layercmd::opacityPercent(r.art().layers()[1]) == 50);
    layercmd::setOpacityPercent(r.state, 1, 500); // clamped
    REQUIRE(r.art().layers()[1].opacity == 255);
    layercmd::moveActiveDown(r.state);
    REQUIRE(r.art().activeLayer() == 0);
    layercmd::moveActiveDown(r.state); // already at the bottom: nothing
    layercmd::select(r.state, 1);
    REQUIRE(r.art().activeLayer() == 1);
    layercmd::toggleVisible(r.state, 1);
    REQUIRE_FALSE(r.art().layers()[1].visible);
    layercmd::mergeActiveDown(r.state);
    REQUIRE(r.art().layerCount() == 1);
    while (layercmd::canAdd(r.state))
        layercmd::add(r.state);
    layercmd::add(r.state);
    REQUIRE(r.state.notice.current().find("at most") != std::string::npos);
}
