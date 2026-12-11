#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include "core/image/raster_image.hpp"

// Port: the system clipboard. liteui owns it (Windows, and Wayland through its own
// data device or wl-copy / xclip), so core/ asks this interface. App installs the
// liteui implementation (ui/platform/liteui_clipboard.hpp) into AppState::ports;
// the unit tests install a fake. Until then the null clipboard below holds
// nothing and accepts nothing.
//
// UI thread only (the Wayland clipboard needs the focused window).

// Where a copy ended up. ProcessOnly is the Wayland case "the compositor ignored
// the copy" (the window had no focus or recent input): paste inside this program
// still works, other programs will not see it, and the UI should say so.
enum class ClipboardStore : std::uint8_t
{
    Failed,      // nothing was stored (an invalid image)
    ProcessOnly, // kept in this process only
    System,      // the operating system's clipboard took it
};

class ClipboardPort
{
public:
    virtual ~ClipboardPort() = default;

    // True when something that looks like an image is offered. May start a helper
    // process on Linux: ask on demand, not every frame.
    virtual bool hasImage() = 0;
    // nullopt when there is no image or it cannot be decoded.
    virtual std::optional<RasterImage> getImage() = 0;
    virtual ClipboardStore setImage(const RasterImage& image) = 0;

    // Text is UTF-8 with LF line ends. getText gives "" when there is none.
    virtual std::string getText() = 0;
    virtual void setText(const std::string& utf8) = 0;
};

// What AppState holds until the App installs a real clipboard.
class NullClipboard final : public ClipboardPort
{
public:
    bool hasImage() override { return false; }
    std::optional<RasterImage> getImage() override { return std::nullopt; }
    ClipboardStore setImage(const RasterImage&) override { return ClipboardStore::Failed; }
    std::string getText() override { return {}; }
    void setText(const std::string&) override {}
};
