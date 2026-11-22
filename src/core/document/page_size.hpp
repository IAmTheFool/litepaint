#pragma once
#include <array>
#include <optional>
#include <string_view>
#include "core/document/drawing.hpp"

// The page sizes the New dialog offers, in document units.
struct PagePreset
{
    const char* name;
    int width, height;
};

inline constexpr std::array<PagePreset, 4> kPagePresets{{
    PagePreset{"Letter", 816, 1056},
    PagePreset{"A4", 794, 1123},
    PagePreset{"HD", 1920, 1080},
    PagePreset{"Square", 1024, 1024},
}};

// Reads a page width or height typed by the user: whole decimal digits only
// (spaces around them are ignored), from kMinPageSize to kMaxPageSize.
// Anything else ("", "0", "8193", "12a", "-5", "1e3", "3.5") gives nullopt.
inline std::optional<int> parsePageSize(std::string_view text)
{
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ')
        text.remove_suffix(1);
    if (text.empty() || text.size() > 5) // more than 5 digits is over the limit anyway
        return std::nullopt;
    int v = 0;
    for (char c : text)
    {
        if (c < '0' || c > '9')
            return std::nullopt;
        v = v * 10 + (c - '0');
    }
    if (v < kMinPageSize || v > kMaxPageSize)
        return std::nullopt;
    return v;
}
