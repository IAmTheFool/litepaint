#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The LZW coding inside a GIF: variable-width codes (minimum code size + 1 up to 12 bits),
// packed least significant bit first, with a clear code and an end-of-information code
// after the literals. Pure (no liteui); the GIF writer and reader wrap it with the file
// structure (gif_encode.hpp, gif_decode.hpp).
//
// The width rule is the subtle part, so it is written down once. The writer adds a
// dictionary entry after each code it emits; the reader adds one a code later (it needs the
// next code's first character). So the writer widens its codes when the entry it just added
// is the first that no longer fits (index == 1 << width), and the reader when its next free
// index reaches 1 << width: the same moment, seen from the two sides. After the last code
// the reader still adds an entry, so the writer applies the same test before the end code.
namespace gif
{
inline constexpr int kMaxCodeBits = 12;
inline constexpr unsigned kTableSize = 1u << kMaxCodeBits;

namespace lzw_detail
{
// Codes go in least significant bit first.
class BitWriter
{
public:
    explicit BitWriter(std::vector<std::uint8_t>& out) : out_(out) {}
    void put(unsigned code, int bits)
    {
        acc_ |= code << used_;
        used_ += bits;
        while (used_ >= 8)
        {
            out_.push_back(static_cast<std::uint8_t>(acc_ & 0xFFu));
            acc_ >>= 8;
            used_ -= 8;
        }
    }
    void flush()
    {
        if (used_ > 0)
            out_.push_back(static_cast<std::uint8_t>(acc_ & 0xFFu));
        acc_ = 0;
        used_ = 0;
    }

private:
    std::vector<std::uint8_t>& out_;
    unsigned acc_ = 0;
    int used_ = 0;
};
} // namespace lzw_detail

// The LZW bytes (not yet cut into GIF sub-blocks) for `pixels`, each a palette index below
// 1 << minSize (2 to 8). The same input always gives the same bytes.
inline std::vector<std::uint8_t> lzwEncode(std::span<const std::uint8_t> pixels, int minSize)
{
    constexpr unsigned kHashBits = 13; // twice the table, so probing stays short
    constexpr unsigned kHashSize = 1u << kHashBits;
    constexpr unsigned kEmpty = 0xFFFFFFFFu;

    std::vector<std::uint8_t> out;
    lzw_detail::BitWriter w(out);
    const unsigned clear = 1u << minSize, eoi = clear + 1;
    unsigned next = eoi + 1;
    int width = minSize + 1;
    unsigned sinceClear = 0; // codes written since the last clear code
    std::vector<unsigned> keys(kHashSize, kEmpty), codes(kHashSize, 0);

    w.put(clear, width);
    if (pixels.empty())
    {
        w.put(eoi, width);
        w.flush();
        return out;
    }
    unsigned prefix = pixels[0];
    for (std::size_t i = 1; i < pixels.size(); ++i)
    {
        const unsigned c = pixels[i];
        const unsigned key = (prefix << 8) | c;
        unsigned h = (key * 2654435761u) >> (32 - kHashBits);
        while (keys[h] != kEmpty && keys[h] != key)
            h = (h + 1) & (kHashSize - 1);
        if (keys[h] == key)
        {
            prefix = codes[h];
            continue;
        }
        w.put(prefix, width);
        ++sinceClear;
        if (next < kTableSize)
        {
            keys[h] = key;
            codes[h] = next;
            if (next == (1u << width) && width < kMaxCodeBits)
                ++width;
            ++next;
        }
        else // the table is full: start again
        {
            w.put(clear, width);
            std::fill(keys.begin(), keys.end(), kEmpty);
            next = eoi + 1;
            width = minSize + 1;
            sinceClear = 0;
        }
        prefix = c;
    }
    w.put(prefix, width);
    ++sinceClear;
    if (sinceClear >= 2 && next == (1u << width) && width < kMaxCodeBits)
        ++width; // the reader adds an entry for this code too, and may widen before the end code
    w.put(eoi, width);
    w.flush();
    return out;
}

// Decodes exactly `total` palette indices from `data` into `out`. False with the reason in
// `error` (and `out` cleared) when the data is not valid LZW, ends before `total` pixels, or
// could not possibly produce that many: a code makes at most 4096 pixels, so a few bytes
// cannot honestly fill a huge picture, and nothing is allocated for one that cannot.
// Pixels past `total` are ignored. A missing end code is accepted once `total` is reached.
inline bool lzwDecode(std::span<const std::uint8_t> data, int minSize, std::size_t total, std::vector<std::uint8_t>& out,
                      std::string& error)
{
    out.clear();
    auto fail = [&](const char* why)
    {
        error = why;
        out.clear();
        return false;
    };
    error.clear();
    if (minSize < 2 || minSize > 8)
        return fail("The GIF has a wrong code size");
    const std::uint64_t mostCodes = static_cast<std::uint64_t>(data.size()) * 8 / static_cast<std::uint64_t>(minSize + 1);
    if (static_cast<std::uint64_t>(total) > (mostCodes + 1) * kTableSize)
        return fail("The GIF file is cut off");
    out.resize(total);

    const unsigned clear = 1u << minSize, eoi = clear + 1;
    std::array<std::uint16_t, kTableSize> prefixOf{};
    std::array<std::uint8_t, kTableSize> suffixOf{};
    std::array<std::uint8_t, kTableSize + 1> stack{};
    unsigned next = eoi + 1;
    int width = minSize + 1;
    constexpr unsigned kNone = 0xFFFFFFFFu;
    unsigned prev = kNone;
    std::uint8_t firstChar = 0;
    std::size_t produced = 0, at = 0;
    unsigned acc = 0;
    int have = 0;

    while (produced < total)
    {
        while (have < width && at < data.size()) // refill: whole bytes, low bits first
        {
            acc |= static_cast<unsigned>(data[at++]) << have;
            have += 8;
        }
        if (have < width)
            return fail("The GIF file is cut off");
        const unsigned code = acc & ((1u << width) - 1u);
        acc >>= width;
        have -= width;

        if (code == clear)
        {
            next = eoi + 1;
            width = minSize + 1;
            prev = kNone;
            continue;
        }
        if (code == eoi)
            break;
        if (prev == kNone) // the first code after a clear is a plain palette index
        {
            if (code >= clear)
                return fail("The GIF picture data is not valid");
            out[produced++] = static_cast<std::uint8_t>(code);
            prev = code;
            firstChar = static_cast<std::uint8_t>(code);
            continue;
        }

        std::size_t top = 0;
        unsigned c = 0;
        if (code < next)
            c = code;
        else if (code == next && next < kTableSize)
        {
            stack[top++] = firstChar; // the string of `prev`, then its own first character
            c = prev;
        }
        else
            return fail("The GIF picture data is not valid");
        while (c >= clear) // walk the chain of prefixes back to a literal
        {
            stack[top++] = suffixOf[c];
            c = prefixOf[c];
        }
        stack[top++] = static_cast<std::uint8_t>(c);
        const std::uint8_t first = static_cast<std::uint8_t>(c);
        while (top > 0 && produced < total)
            out[produced++] = stack[--top];

        if (next < kTableSize)
        {
            prefixOf[next] = static_cast<std::uint16_t>(prev);
            suffixOf[next] = first;
            ++next;
            if (next == (1u << width) && width < kMaxCodeBits)
                ++width;
        }
        prev = code;
        firstChar = first;
    }
    if (produced < total)
        return fail("The GIF file is cut off");
    return true;
}
} // namespace gif
