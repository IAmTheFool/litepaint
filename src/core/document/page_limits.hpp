#pragma once

// The default picture size (US Letter at 96 dpi), in pixels.
inline constexpr float kPageW = 816.0f;
inline constexpr float kPageH = 1056.0f;

// The picture may be any whole number of pixels from 1 to 8192 on a side. (8192 x
// 8192 is 268 MB of pixels per layer: with the texture's copy and the undo steps, about three
// times that. Lower this if that is too much.)
inline constexpr int kMinPageSize = 1;
inline constexpr int kMaxPageSize = 8192;
