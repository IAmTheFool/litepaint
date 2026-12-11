#pragma once
#include <cstdint>
#include "core/geometry/irect.hpp"
#include "core/raster/bitmap.hpp"

// What a Painter needs from the thing it paints on, so it works on the open
// document (Artwork: every write is recorded for undo) and on a plain bitmap (a
// file being imported, a test).
class PaintSurface
{
public:
    virtual ~PaintSurface() = default;

    virtual Bitmap& pixels() = 0;

    // True while pixels may be written. For the document: while an edit is open.
    virtual bool accepting() const = 0;
    // Changes whenever the painting that was going on is over (a new edit, a new
    // document), so a painter that outlived it can tell and stop.
    virtual std::uint64_t session() const = 0;

    // Called before the first write into the part `r`: the document saves the old
    // pixels there so the edit can be undone.
    virtual void willWrite(const IRect& r) = 0;
    // Called after pixels inside `r` were written (r is at least the changed pixels).
    virtual void wrote(const IRect& r) = 0;
};

// A bare bitmap as a surface: writes are not recorded and nothing is watching.
class PlainSurface final : public PaintSurface
{
public:
    explicit PlainSurface(Bitmap& bitmap) : bitmap_(bitmap) {}
    Bitmap& pixels() override { return bitmap_; }
    bool accepting() const override { return true; }
    std::uint64_t session() const override { return 0; }
    void willWrite(const IRect&) override {}
    void wrote(const IRect&) override {}

private:
    Bitmap& bitmap_;
};
