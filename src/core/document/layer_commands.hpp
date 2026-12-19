#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "core/document/history.hpp"

// The undoable layer operations. Each is a Command (rule 17): apply() does it,
// revert() takes it back and leaves the page exactly as it was, and both return a box that holds
// every pixel of the PICTURE that may look different (all of it: a layer that appears, goes, moves,
// hides or fades can change any pixel). They are made by core/document/layer_ops.hpp, which checks
// the indexes; here an index is trusted.
//
// A command that takes a layer off the page HOLDS it, so bytes() (asked right after apply, as
// History does) counts that memory against the history budget. Adding a layer holds nothing.

// A new layer at `index` (0 is the bottom), which becomes the active one.
class AddLayerCommand final : public Command
{
public:
    AddLayerCommand(std::size_t index, Layer layer) : index_(index), held_(std::move(layer)) {}

    IRect apply(Page& page) override
    {
        previousActive_ = page.active;
        if (held_)
        {
            page.layers.insert(page.layers.begin() + static_cast<std::ptrdiff_t>(index_), std::move(*held_));
            held_.reset();
        }
        page.active = index_;
        return page.bitmap().bounds();
    }
    IRect revert(Page& page) override
    {
        const IRect all = page.bitmap().bounds();
        held_ = std::move(page.layers[index_]);
        page.layers.erase(page.layers.begin() + static_cast<std::ptrdiff_t>(index_));
        page.active = std::min(previousActive_, page.layers.size() - 1);
        return all;
    }
    std::size_t bytes() const override { return held_ ? held_->bitmap.byteSize() : 0; }

private:
    std::size_t index_;
    std::optional<Layer> held_;
    std::size_t previousActive_ = 0;
};

// Takes the layer at `index` away. The active layer becomes the one below it (or the new bottom).
class DeleteLayerCommand final : public Command
{
public:
    explicit DeleteLayerCommand(std::size_t index) : index_(index) {}

    IRect apply(Page& page) override
    {
        const IRect all = page.bitmap().bounds();
        previousActive_ = page.active;
        held_ = std::move(page.layers[index_]);
        page.layers.erase(page.layers.begin() + static_cast<std::ptrdiff_t>(index_));
        page.active = index_ > 0 ? index_ - 1 : 0;
        return all;
    }
    IRect revert(Page& page) override
    {
        if (held_)
        {
            page.layers.insert(page.layers.begin() + static_cast<std::ptrdiff_t>(index_), std::move(*held_));
            held_.reset();
        }
        page.active = previousActive_;
        return page.bitmap().bounds();
    }
    std::size_t bytes() const override { return held_ ? held_->bitmap.byteSize() : 0; }

private:
    std::size_t index_;
    std::optional<Layer> held_;
    std::size_t previousActive_ = 0;
};

// Moves the layer at `from` to place `to`; it stays the active one afterwards.
class MoveLayerCommand final : public Command
{
public:
    MoveLayerCommand(std::size_t from, std::size_t to) : from_(from), to_(to) {}

    IRect apply(Page& page) override
    {
        previousActive_ = page.active;
        relocate(page, from_, to_);
        page.active = to_;
        return page.bitmap().bounds();
    }
    IRect revert(Page& page) override
    {
        relocate(page, to_, from_);
        page.active = previousActive_;
        return page.bitmap().bounds();
    }

private:
    static void relocate(Page& page, std::size_t from, std::size_t to)
    {
        Layer l = std::move(page.layers[from]);
        page.layers.erase(page.layers.begin() + static_cast<std::ptrdiff_t>(from));
        page.layers.insert(page.layers.begin() + static_cast<std::ptrdiff_t>(to), std::move(l));
    }
    std::size_t from_, to_;
    std::size_t previousActive_ = 0;
};

// Changes the name, visibility or opacity of one layer.
class LayerPropsCommand final : public Command
{
public:
    LayerPropsCommand(std::size_t index, LayerProps before, LayerProps after)
        : index_(index), before_(std::move(before)), after_(std::move(after))
    {
    }
    IRect apply(Page& page) override
    {
        page.layers[index_].setProps(after_);
        return page.bitmap().bounds();
    }
    IRect revert(Page& page) override
    {
        page.layers[index_].setProps(before_);
        return page.bitmap().bounds();
    }

private:
    std::size_t index_;
    LayerProps before_, after_;
};

// Paints the layer at `index` onto the one below it and removes it. `merged` is the lower layer's
// new pixels (layers::mergedDown), worked out before the command is made. The lower layer keeps its
// name, visibility and opacity; the result is the active layer.
class MergeDownCommand final : public Command
{
public:
    MergeDownCommand(std::size_t index, Bitmap merged) : index_(index), otherLower_(std::move(merged)) {}

    IRect apply(Page& page) override
    {
        previousActive_ = page.active;
        std::swap(page.layers[index_ - 1].bitmap, otherLower_);
        removed_ = std::move(page.layers[index_]);
        page.layers.erase(page.layers.begin() + static_cast<std::ptrdiff_t>(index_));
        page.active = index_ - 1;
        return page.bitmap().bounds();
    }
    IRect revert(Page& page) override
    {
        if (removed_)
        {
            page.layers.insert(page.layers.begin() + static_cast<std::ptrdiff_t>(index_), std::move(*removed_));
            removed_.reset();
        }
        std::swap(page.layers[index_ - 1].bitmap, otherLower_);
        page.active = previousActive_;
        return page.bitmap().bounds();
    }
    // Asked after apply: the old lower layer and the layer that went.
    std::size_t bytes() const override { return otherLower_.byteSize() + (removed_ ? removed_->bitmap.byteSize() : 0); }

private:
    std::size_t index_;
    Bitmap otherLower_;
    std::optional<Layer> removed_;
    std::size_t previousActive_ = 0;
};

// Makes the whole picture one layer: `flat` is what layers::flatten gave. Hidden layers are not part
// of it (what you see is what you keep). The one layer keeps the bottom layer's name.
class FlattenCommand final : public Command
{
public:
    explicit FlattenCommand(Bitmap flat) : flat_(std::move(flat)) {}

    IRect apply(Page& page) override
    {
        previousActive_ = page.active;
        held_ = std::move(page.layers);
        page.layers.clear();
        page.layers.push_back(Layer{std::move(flat_), held_.front().name});
        page.active = 0;
        return page.bitmap().bounds();
    }
    IRect revert(Page& page) override
    {
        flat_ = std::move(page.layers.front().bitmap);
        page.layers = std::move(held_);
        held_.clear();
        page.active = previousActive_;
        return page.bitmap().bounds();
    }
    // Asked after apply: the layers that went.
    std::size_t bytes() const override
    {
        std::size_t total = 0;
        for (const Layer& l : held_)
            total += l.bitmap.byteSize();
        return total;
    }

private:
    Bitmap flat_;
    std::vector<Layer> held_;
    std::size_t previousActive_ = 0;
};
