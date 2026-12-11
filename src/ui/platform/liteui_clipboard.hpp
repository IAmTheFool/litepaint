#pragma once
#include "liteui.hpp"
#include "core/clipboard/clipboard_port.hpp"

// The ClipboardPort, backed by liteui's clipboard with its in-process fallback:
// when the operating system cannot be asked, or refuses a copy (Wayland without
// focus), a copy is still kept here so a paste inside this program works, and
// setImage says so through ClipboardStore::ProcessOnly. Stateless; the fallback
// copy lives in liteui. UI thread only.
class LiteuiClipboard final : public ClipboardPort
{
public:
    bool hasImage() override { return liteui_clipboard::hasImageWithFallback(); }

    std::optional<RasterImage> getImage() override
    {
        std::optional<CanvasImage> img = liteui_clipboard::getImageWithFallback();
        if (!img)
            return std::nullopt;
        RasterImage out;
        out.width = img->width;
        out.height = img->height;
        out.rgba = std::move(img->pixels);
        if (!out.valid())
            return std::nullopt;
        return out;
    }

    ClipboardStore setImage(const RasterImage& image) override
    {
        if (!image.valid())
            return ClipboardStore::Failed;
        CanvasImage img(image.width, image.height);
        img.pixels = image.rgba;
        return liteui_clipboard::setImageWithFallback(img) ? ClipboardStore::System : ClipboardStore::ProcessOnly;
    }

    std::string getText() override { return liteui_clipboard::toLF(liteui_clipboard::getTextWithFallback()); }
    void setText(const std::string& utf8) override { liteui_clipboard::setTextWithFallback(utf8); }
};
