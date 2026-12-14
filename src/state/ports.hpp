#pragma once
#include "core/clipboard/clipboard_port.hpp"
#include "core/image/image_codec.hpp"
#include "core/text/text_engine.hpp"

// The services the program needs from the platform, as interfaces (the "ports" of
// core/image and core/clipboard). They start as the null objects, so code that
// uses them never checks for a missing one; App installs the liteui versions at
// start-up, exactly as it installs the WorkerPool into BackgroundState, and a test
// installs a fake.
//
// The installed objects must outlive every use (App declares them before the
// window and the state that use them). Passing nullptr puts the null object back.
class Ports
{
public:
    Ports() = default;
    Ports(const Ports&) = delete;
    Ports& operator=(const Ports&) = delete;

    void useImageCodec(ImageCodec* codec) { codec_ = codec ? codec : &nullCodec_; }
    void useClipboard(ClipboardPort* clipboard) { clipboard_ = clipboard ? clipboard : &nullClipboard_; }

    void useTextEngine(TextEngine* text) { text_ = text ? text : &nullText_; }

    TextEngine& textEngine() const { return *text_; }
    ImageCodec& imageCodec() const { return *codec_; }
    ClipboardPort& clipboard() const { return *clipboard_; }

private:
    NullImageCodec nullCodec_;
    NullClipboard nullClipboard_;
    NullTextEngine nullText_;
    ImageCodec* codec_ = &nullCodec_;
    ClipboardPort* clipboard_ = &nullClipboard_;
    TextEngine* text_ = &nullText_;
};
