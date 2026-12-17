#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Where the ticks of a pixel ruler go, for the View tab's rulers. Pure arithmetic
// (no liteui), so it is unit-tested without a window.
//
// A ruler measures document pixels. It shows a label on every "major" tick and the
// major step is the smallest of 1, 2, 5, 10, 20, 50, 100, ... that leaves at least
// kRulerLabelGap logical units between two labels, so the numbers never touch at any
// zoom. Between two majors come minor ticks (a tenth of the major step, or every
// pixel when the step is 1, 2 or 5) and, from a step of 10 up, a taller tick at the
// half.

inline constexpr float kRulerLabelGap = 64.0f;
inline constexpr long kMaxRulerTicks = 20000; // a guard; a real ruler has a few hundred

enum class RulerTickLevel
{
    Minor,
    Mid,
    Major
};

struct RulerTick
{
    float pos = 0;  // along the ruler, in the same logical units as `origin` and `length`
    long value = 0; // the document pixel it stands for
    RulerTickLevel level = RulerTickLevel::Minor;
};

struct RulerScale
{
    long major = 1; // document pixels between two labelled ticks
    long minor = 1; // between two ticks of any kind (equal to major when no minor ticks fit)
    bool mid = false;
};

// The scale at `k` logical units per document pixel. Never throws and never
// returns a step below 1; a k that is not positive and finite gets major 1.
inline RulerScale rulerScale(float k)
{
    auto make = [](long m)
    {
        RulerScale s;
        s.major = m;
        s.minor = m >= 10 ? m / 10 : 1;
        s.mid = m >= 10;
        return s;
    };
    if (!(k > 0.0f) || !std::isfinite(k))
        return make(1);
    for (long p = 1; p <= 100'000'000L; p *= 10)
        for (const long lead : {1L, 2L, 5L})
            if (static_cast<float>(p * lead) * k >= kRulerLabelGap)
                return make(p * lead);
    return make(1'000'000'000L);
}

namespace ruler_detail
{
// A remainder that is never negative, so ticks left of 0 line up like the others.
inline long floorMod(long a, long b)
{
    const long r = a % b;
    return r < 0 ? r + b : r;
}
} // namespace ruler_detail

// The ticks that fall inside 0..length on a ruler whose document pixel 0 is at
// `origin` and whose pixels are `k` logical units wide. In increasing position.
inline std::vector<RulerTick> rulerTicks(float origin, float k, float length)
{
    std::vector<RulerTick> out;
    if (!(k > 0.0f) || !(length > 0.0f) || !std::isfinite(k) || !std::isfinite(origin) || !std::isfinite(length))
        return out;
    const RulerScale s = rulerScale(k);
    const double lo = (0.0 - static_cast<double>(origin)) / static_cast<double>(k);
    const double hi = (static_cast<double>(length) - static_cast<double>(origin)) / static_cast<double>(k);
    constexpr double kLimit = 1.0e9; // keeps the casts below inside a long
    if (hi < -kLimit || lo > kLimit)
        return out;
    const double minor = static_cast<double>(s.minor);
    long first = static_cast<long>(std::ceil(std::max(lo, -kLimit) / minor));
    long last = static_cast<long>(std::floor(std::min(hi, kLimit) / minor));
    if (last - first > kMaxRulerTicks)
        last = first + kMaxRulerTicks;
    for (long i = first; i <= last; ++i)
    {
        RulerTick t;
        t.value = i * s.minor;
        t.pos = origin + static_cast<float>(t.value) * k;
        if (ruler_detail::floorMod(t.value, s.major) == 0)
            t.level = RulerTickLevel::Major;
        else if (s.mid && ruler_detail::floorMod(t.value, s.major / 2) == 0)
            t.level = RulerTickLevel::Mid;
        out.push_back(t);
    }
    return out;
}
