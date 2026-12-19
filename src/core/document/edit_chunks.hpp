#pragma once
#include <cstddef>
#include <utility>
#include <vector>
#include "core/document/changed_region.hpp"
#include "core/document/pixel_delta.hpp"
#include "core/geometry/irect.hpp"
#include "core/raster/bitmap.hpp"

// The old pixels an edit saves: the first write into each 128 x 128 square of the
// bitmap being edited copies that square, so the edit can be undone and costs memory only for the
// squares it crossed. Artwork owns one and hands it the ACTIVE layer's bitmap; an edit never spans
// two layers (choosing another layer ends the edit).
class EditChunks
{
public:
    // Forgets everything and sizes the squares for a bitmap of this size.
    void reset(int width, int height)
    {
        cols_ = (width + kChunkSize - 1) / kChunkSize;
        const int rows = (height + kChunkSize - 1) / kChunkSize;
        slot_.assign(static_cast<std::size_t>(cols_) * static_cast<std::size_t>(rows), -1);
        saved_.clear();
    }

    // Saves the squares `r` reaches (clipped to `bm`) that this edit has not saved yet.
    void touch(const Bitmap& bm, const IRect& r)
    {
        const IRect c = bm.bounds().intersect(r);
        if (c.empty())
            return;
        for (int cy = c.y0 / kChunkSize; cy <= (c.y1 - 1) / kChunkSize; ++cy)
            for (int cx = c.x0 / kChunkSize; cx <= (c.x1 - 1) / kChunkSize; ++cx)
            {
                int& slot = slot_[index(cx, cy)];
                if (slot >= 0)
                    continue;
                const IRect sq = square(bm, cx, cy);
                slot = static_cast<int>(saved_.size());
                saved_.push_back(Saved{sq, bm.extract(sq)});
            }
    }

    // The squares whose pixels differ from what they were when saved, with before and after. Ends the
    // edit's saving.
    std::vector<ChunkDelta> take(const Bitmap& bm)
    {
        std::vector<ChunkDelta> deltas;
        for (Saved& s : saved_)
        {
            Bitmap after = bm.extract(s.rect);
            if (!(after == s.before))
                deltas.push_back(ChunkDelta{s.rect, PixelBlock(std::move(s.before)), PixelBlock(std::move(after))});
        }
        release();
        return deltas;
    }

    // Puts every saved square back on `bm` and adds each to `changed`. Ends the edit's saving.
    void putBack(Bitmap& bm, ChangedRegion& changed)
    {
        for (const Saved& s : saved_)
        {
            bm.blit(s.before, s.rect.x0, s.rect.y0);
            changed.add(s.rect);
        }
        release();
    }

private:
    struct Saved
    {
        IRect rect;
        Bitmap before;
    };

    std::size_t index(int cx, int cy) const
    {
        return static_cast<std::size_t>(cy) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(cx);
    }
    static IRect square(const Bitmap& bm, int cx, int cy)
    {
        return bm.bounds().intersect(IRect{cx * kChunkSize, cy * kChunkSize, (cx + 1) * kChunkSize, (cy + 1) * kChunkSize});
    }
    void release()
    {
        for (const Saved& s : saved_)
            slot_[index(s.rect.x0 / kChunkSize, s.rect.y0 / kChunkSize)] = -1;
        saved_.clear();
    }

    int cols_ = 0;
    std::vector<int> slot_;    // per square: index into saved_, or -1 when not saved in this edit
    std::vector<Saved> saved_; // the old pixels of the squares this edit reached
};
