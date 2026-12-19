#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Raw DEFLATE decoding (RFC 1951), for the compressed entries of a zip file (OpenRaster files made by
// other programs are compressed). It follows the structure of zlib's `puff`: canonical Huffman codes read
// one bit at a time. Small, slow-ish (a layer takes well under a second) and strict: any malformed stream,
// a stream that ends early, or output beyond `limit` bytes is refused. Writing never needs it (zip.hpp
// stores). Pure, no globals: safe on a worker thread.
namespace zip
{

namespace inflate_detail
{
struct Huffman
{
    std::array<std::uint16_t, 16> count{};
    std::array<std::uint16_t, 288> symbol{};
};

// False for an over-subscribed set of lengths. An incomplete one is allowed (a single distance code).
inline bool construct(Huffman& h, const std::uint8_t* length, int n)
{
    h.count.fill(0);
    for (int s = 0; s < n; ++s)
        ++h.count[length[s]];
    int left = 1;
    for (std::size_t len = 1; len < 16; ++len)
    {
        left <<= 1;
        left -= h.count[len];
        if (left < 0)
            return false;
    }
    std::array<std::uint16_t, 16> offs{};
    for (std::size_t len = 1; len < 15; ++len)
        offs[len + 1] = static_cast<std::uint16_t>(offs[len] + h.count[len]);
    for (int s = 0; s < n; ++s)
        if (length[s] != 0)
            h.symbol[offs[length[s]]++] = static_cast<std::uint16_t>(s);
    return true;
}

class Reader
{
public:
    explicit Reader(std::span<const std::uint8_t> in) : in_(in) {}

    // `need` bits, least significant first. False at the end of the input.
    bool bits(int need, std::uint32_t& value)
    {
        std::uint32_t v = buf_;
        while (cnt_ < need)
        {
            if (pos_ >= in_.size())
                return false;
            v |= static_cast<std::uint32_t>(in_[pos_++]) << cnt_;
            cnt_ += 8;
        }
        buf_ = v >> need;
        cnt_ -= need;
        value = v & ((1u << need) - 1u);
        return true;
    }

    // The symbol of the next code, or -1 for a bad code or the end of the input.
    int decode(const Huffman& h)
    {
        int code = 0, first = 0, index = 0;
        for (std::size_t len = 1; len < 16; ++len)
        {
            std::uint32_t bit = 0;
            if (!bits(1, bit))
                return -1;
            code |= static_cast<int>(bit);
            const int count = h.count[len];
            if (code - count < first)
            {
                const int at = index + (code - first);
                return h.symbol[static_cast<std::size_t>(at)];
            }
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
        }
        return -1;
    }

    // Throws away the bits left in the current byte (before a stored block).
    void alignToByte()
    {
        buf_ = 0;
        cnt_ = 0;
    }
    bool bytes(std::size_t n, std::vector<std::uint8_t>& out, std::size_t limit)
    {
        if (n > in_.size() - pos_ || out.size() + n > limit)
            return false;
        out.insert(out.end(), in_.begin() + static_cast<std::ptrdiff_t>(pos_), in_.begin() + static_cast<std::ptrdiff_t>(pos_ + n));
        pos_ += n;
        return true;
    }

private:
    std::span<const std::uint8_t> in_;
    std::size_t pos_ = 0;
    std::uint32_t buf_ = 0;
    int cnt_ = 0;
};

inline constexpr std::array<std::uint16_t, 29> kLenBase{3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
inline constexpr std::array<std::uint8_t, 29> kLenExtra{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
inline constexpr std::array<std::uint16_t, 30> kDistBase{1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                                         193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
inline constexpr std::array<std::uint8_t, 30> kDistExtra{0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

// The literal/length and distance codes of one block.
inline bool codes(Reader& r, const Huffman& lit, const Huffman& dist, std::vector<std::uint8_t>& out, std::size_t limit)
{
    for (;;)
    {
        const int sym = r.decode(lit);
        if (sym < 0)
            return false;
        if (sym < 256)
        {
            if (out.size() >= limit)
                return false;
            out.push_back(static_cast<std::uint8_t>(sym));
            continue;
        }
        if (sym == 256)
            return true;
        const std::size_t li = static_cast<std::size_t>(sym - 257);
        if (li >= kLenBase.size())
            return false;
        std::uint32_t extra = 0;
        if (!r.bits(kLenExtra[li], extra))
            return false;
        const std::size_t len = kLenBase[li] + extra;
        const int ds = r.decode(dist);
        if (ds < 0 || static_cast<std::size_t>(ds) >= kDistBase.size())
            return false;
        if (!r.bits(kDistExtra[static_cast<std::size_t>(ds)], extra))
            return false;
        const std::size_t back = kDistBase[static_cast<std::size_t>(ds)] + extra;
        if (back > out.size() || out.size() + len > limit)
            return false;
        for (std::size_t i = 0; i < len; ++i)
            out.push_back(out[out.size() - back]);
    }
}

inline bool fixedBlock(Reader& r, std::vector<std::uint8_t>& out, std::size_t limit)
{
    std::array<std::uint8_t, 288> lengths{};
    for (std::size_t s = 0; s < 288; ++s)
        lengths[s] = s < 144 ? 8 : s < 256 ? 9 : s < 280 ? 7 : 8;
    Huffman lit, dist;
    construct(lit, lengths.data(), 288);
    std::array<std::uint8_t, 30> dl;
    dl.fill(5);
    construct(dist, dl.data(), 30);
    return codes(r, lit, dist, out, limit);
}

inline bool dynamicBlock(Reader& r, std::vector<std::uint8_t>& out, std::size_t limit)
{
    std::uint32_t nlen = 0, ndist = 0, ncode = 0;
    if (!r.bits(5, nlen) || !r.bits(5, ndist) || !r.bits(4, ncode))
        return false;
    nlen += 257;
    ndist += 1;
    ncode += 4;
    if (nlen > 286 || ndist > 30)
        return false;
    static constexpr std::array<std::uint8_t, 19> order{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    std::array<std::uint8_t, 320> lengths{};
    for (std::uint32_t i = 0; i < ncode; ++i)
    {
        std::uint32_t v = 0;
        if (!r.bits(3, v))
            return false;
        lengths[order[i]] = static_cast<std::uint8_t>(v);
    }
    Huffman lencode;
    if (!construct(lencode, lengths.data(), 19))
        return false;
    lengths.fill(0);
    std::uint32_t index = 0;
    while (index < nlen + ndist)
    {
        const int sym = r.decode(lencode);
        if (sym < 0)
            return false;
        if (sym < 16)
        {
            lengths[index++] = static_cast<std::uint8_t>(sym);
            continue;
        }
        std::uint8_t previous = 0;
        std::uint32_t repeat = 0;
        if (sym == 16)
        {
            if (index == 0)
                return false;
            previous = lengths[index - 1];
            if (!r.bits(2, repeat))
                return false;
            repeat += 3;
        }
        else if (sym == 17)
        {
            if (!r.bits(3, repeat))
                return false;
            repeat += 3;
        }
        else
        {
            if (!r.bits(7, repeat))
                return false;
            repeat += 11;
        }
        if (index + repeat > nlen + ndist)
            return false;
        while (repeat-- > 0)
            lengths[index++] = previous;
    }
    if (lengths[256] == 0)
        return false; // no end-of-block code
    Huffman lit, dist;
    if (!construct(lit, lengths.data(), static_cast<int>(nlen)) || !construct(dist, lengths.data() + nlen, static_cast<int>(ndist)))
        return false;
    return codes(r, lit, dist, out, limit);
}
} // namespace inflate_detail

// Appends the decoded bytes of the DEFLATE stream `in` to `out`. False (and `out` unspecified) for a bad
// stream or one that would make more than `limit` bytes in total.
inline bool inflate(std::span<const std::uint8_t> in, std::vector<std::uint8_t>& out, std::size_t limit)
{
    using namespace inflate_detail;
    Reader r(in);
    std::uint32_t last = 0;
    do
    {
        std::uint32_t type = 0;
        if (!r.bits(1, last) || !r.bits(2, type))
            return false;
        bool ok = false;
        if (type == 0)
        {
            r.alignToByte();
            std::uint32_t len = 0, nlen = 0;
            ok = r.bits(16, len) && r.bits(16, nlen) && (len ^ 0xFFFFu) == nlen && r.bytes(len, out, limit);
        }
        else if (type == 1)
            ok = fixedBlock(r, out, limit);
        else if (type == 2)
            ok = dynamicBlock(r, out, limit);
        if (!ok)
            return false;
    } while (!last);
    return true;
}

} // namespace zip
