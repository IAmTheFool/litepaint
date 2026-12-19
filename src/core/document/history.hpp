#pragma once
#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/layer.hpp"
#include "core/geometry/irect.hpp"
#include "core/raster/bitmap.hpp"

// The part of a document that edits change: the picture, as layers bottom to top,
// and which one the tools paint on. There is always at least one layer, all the same size.
// bitmap() is the ACTIVE layer's pixels, which is what every tool reads and writes.
struct Page
{
    std::vector<Layer> layers;
    std::size_t active = 0;

    Page() : layers(1) {}
    explicit Page(Bitmap bitmap) { layers.push_back(Layer{std::move(bitmap), "Background"}); }

    Bitmap& bitmap() { return layers[active].bitmap; }
    const Bitmap& bitmap() const { return layers[active].bitmap; }
};

// One undoable edit. apply() does it, revert() takes it back; both must leave the
// page exactly as it was before the matching call, and both return the box of
// pixels they changed (a box that is too big is fine, one that is too small is a
// bug: the canvas repaints only that). bytes() is the memory the command holds,
// which the history counts against its budget.
class Command
{
public:
    virtual ~Command() = default;
    virtual IRect apply(Page& page) = 0;
    virtual IRect revert(Page& page) = 0;
    virtual std::size_t bytes() const { return 0; }
};

// A change of picture size (Crop) or of every pixel at once (a turn): the bitmap of EVERY layer, one
// per layer, counted against the history budget. The layers' names, visibility and opacity stay.
class ReplaceBitmapsCommand final : public Command
{
public:
    // Holds the bitmaps that are not on the page. apply and revert swap them with the page's,
    // so they must alternate, starting with apply (History does).
    explicit ReplaceBitmapsCommand(std::vector<Bitmap> after) : held_(std::move(after)) {}
    IRect apply(Page& page) override { return swapWith(page); }
    IRect revert(Page& page) override { return swapWith(page); }
    // Asked after apply: the old pictures.
    std::size_t bytes() const override
    {
        std::size_t total = 0;
        for (const Bitmap& b : held_)
            total += b.byteSize();
        return total;
    }

private:
    IRect swapWith(Page& page)
    {
        for (std::size_t i = 0; i < held_.size() && i < page.layers.size(); ++i)
            std::swap(page.layers[i].bitmap, held_[i]);
        return page.bitmap().bounds();
    }
    std::vector<Bitmap> held_;
};

// The undo and redo stacks. It does not know what an Artwork is: it applies
// commands to a Page it is handed.
//
// It keeps at most kMaxSteps undo steps AND at most `budget` bytes of them (the
// default is 256 MiB), dropping the OLDEST first. The newest step is never dropped
// to meet the budget, even when it alone is bigger: the last thing the user did
// can always be undone. Redo steps are not counted: they hold what undo steps held.
class History
{
public:
    static constexpr std::size_t kMaxSteps = 50; // what classic Paint keeps
    static constexpr std::size_t kDefaultByteBudget = std::size_t{256} << 20;

    explicit History(std::size_t byteBudget = kDefaultByteBudget) : budget_(byteBudget) {}
    // Commands are owned, so a History moves but is never copied. Spelled out
    // because std::deque<unique_ptr> still reports itself copyable to
    // std::is_copy_constructible: the error would only show where it is used.
    History(const History&) = delete;
    History& operator=(const History&) = delete;
    History(History&&) noexcept = default;
    History& operator=(History&&) noexcept = default;

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::size_t undoSteps() const { return undo_.size(); }
    std::size_t redoSteps() const { return redo_.size(); }
    std::size_t undoBytes() const { return undoBytes_; }
    std::size_t byteBudget() const { return budget_; }

    // Applies `cmd` to the page and records it. Discards the redo steps. Returns
    // what apply() changed.
    IRect execute(Page& page, std::unique_ptr<Command> cmd)
    {
        const IRect box = cmd->apply(page);
        record(std::move(cmd));
        return box;
    }

    // Records an edit that is already on the page. Discards the redo steps.
    void record(std::unique_ptr<Command> cmd)
    {
        redo_.clear();
        const std::size_t bytes = cmd->bytes();
        undo_.push_back(Entry{std::move(cmd), bytes});
        undoBytes_ += bytes;
        while (undo_.size() > kMaxSteps || (undoBytes_ > budget_ && undo_.size() > 1))
        {
            undoBytes_ -= undo_.front().bytes;
            undo_.pop_front();
        }
    }

    void discardRedo() { redo_.clear(); }

    // Takes back the newest step; the box of changed pixels, or nothing when there is none.
    std::optional<IRect> undo(Page& page)
    {
        if (undo_.empty())
            return std::nullopt;
        Entry e = std::move(undo_.back());
        undo_.pop_back();
        undoBytes_ -= e.bytes;
        const IRect box = e.cmd->revert(page);
        redo_.push_back(std::move(e));
        return box;
    }

    std::optional<IRect> redo(Page& page)
    {
        if (redo_.empty())
            return std::nullopt;
        Entry e = std::move(redo_.back());
        redo_.pop_back();
        const IRect box = e.cmd->apply(page);
        undoBytes_ += e.bytes;
        undo_.push_back(std::move(e));
        return box;
    }

    void reset()
    {
        undo_.clear();
        redo_.clear();
        undoBytes_ = 0;
    }

private:
    struct Entry
    {
        std::unique_ptr<Command> cmd;
        std::size_t bytes = 0;
    };

    std::deque<Entry> undo_;
    std::vector<Entry> redo_;
    std::size_t undoBytes_ = 0;
    std::size_t budget_;
};
