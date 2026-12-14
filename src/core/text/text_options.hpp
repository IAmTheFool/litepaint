#pragma once
#include <string>

// How the Text tool writes: what the ribbon's Text tab changes. One setting for
// the whole box.
struct TextOptions
{
    std::string family;  // empty = the platform's default font
    float size = 24.0f;  // in picture pixels
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    bool opaque = false; // fill the box with Color 2 behind the text

    bool operator==(const TextOptions&) const = default;
};

inline constexpr float kTextSizes[] = {8, 10, 12, 14, 16, 18, 24, 32, 48, 64, 96, 144};
