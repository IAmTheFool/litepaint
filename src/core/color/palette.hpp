#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include "core/color/rgba.hpp"

// The ribbon's default palette: two rows of ten, as in Paint.
inline constexpr std::array<Rgba8, 20> kPaintPalette{{
    Rgba8{0, 0, 0, 255},       Rgba8{127, 127, 127, 255}, Rgba8{136, 0, 21, 255},   Rgba8{237, 28, 36, 255},
    Rgba8{255, 127, 39, 255},  Rgba8{255, 242, 0, 255},   Rgba8{34, 177, 76, 255},  Rgba8{0, 162, 232, 255},
    Rgba8{63, 72, 204, 255},   Rgba8{163, 73, 164, 255},  Rgba8{255, 255, 255, 255}, Rgba8{195, 195, 195, 255},
    Rgba8{185, 122, 87, 255},  Rgba8{255, 174, 201, 255}, Rgba8{255, 201, 14, 255}, Rgba8{239, 228, 176, 255},
    Rgba8{181, 230, 29, 255},  Rgba8{153, 217, 234, 255}, Rgba8{112, 146, 190, 255}, Rgba8{200, 191, 231, 255},
}};

// The Edit Colors dialog's basic colors: 8 columns by 6 rows (hue across, a few
// lightness steps down).
inline constexpr std::array<Rgba8, 48> kBasicColors{{
    Rgba8{255, 128, 128, 255}, Rgba8{255, 255, 128, 255}, Rgba8{128, 255, 128, 255}, Rgba8{0, 255, 128, 255},
    Rgba8{128, 255, 255, 255}, Rgba8{0, 128, 255, 255},   Rgba8{255, 128, 192, 255}, Rgba8{255, 128, 255, 255},
    Rgba8{255, 0, 0, 255},     Rgba8{255, 255, 0, 255},   Rgba8{128, 255, 0, 255},   Rgba8{0, 255, 64, 255},
    Rgba8{0, 255, 255, 255},   Rgba8{0, 128, 192, 255},   Rgba8{128, 128, 192, 255}, Rgba8{255, 0, 255, 255},
    Rgba8{128, 64, 64, 255},   Rgba8{255, 128, 64, 255},  Rgba8{0, 255, 0, 255},     Rgba8{0, 128, 128, 255},
    Rgba8{0, 64, 128, 255},    Rgba8{128, 128, 255, 255}, Rgba8{128, 0, 64, 255},    Rgba8{255, 0, 128, 255},
    Rgba8{128, 0, 0, 255},     Rgba8{255, 128, 0, 255},   Rgba8{0, 128, 0, 255},     Rgba8{0, 128, 64, 255},
    Rgba8{0, 0, 255, 255},     Rgba8{0, 0, 160, 255},     Rgba8{128, 0, 128, 255},   Rgba8{128, 0, 255, 255},
    Rgba8{64, 0, 0, 255},      Rgba8{128, 64, 0, 255},    Rgba8{0, 64, 0, 255},      Rgba8{0, 64, 64, 255},
    Rgba8{0, 0, 128, 255},     Rgba8{0, 0, 64, 255},      Rgba8{64, 0, 64, 255},     Rgba8{64, 0, 128, 255},
    Rgba8{0, 0, 0, 255},       Rgba8{128, 128, 0, 255},   Rgba8{128, 128, 64, 255},  Rgba8{128, 128, 128, 255},
    Rgba8{64, 128, 128, 255},  Rgba8{192, 192, 192, 255}, Rgba8{64, 0, 64, 255},     Rgba8{255, 255, 255, 255},
}};

// The colors the user saved with "Add to Custom Colors": 16 slots, filled in
// order and then reused from the first, oldest first. The ribbon shows the first
// kRibbonShown of them. Kept between runs in the settings file (io/settings_file.hpp),
// which is why the slots and the next one can be read back and put back.
class CustomColors
{
public:
    static constexpr std::size_t kSlots = 16;
    static constexpr std::size_t kRibbonShown = 10;
    using Slots = std::array<std::optional<Rgba8>, kSlots>;

    // The color in slot `i`, or nothing when it is empty or `i` is out of range.
    std::optional<Rgba8> slot(std::size_t i) const
    {
        return i < kSlots ? slots_[i] : std::nullopt;
    }

    // Saves `c` in the next slot and returns that slot's index.
    std::size_t add(const Rgba8& c)
    {
        const std::size_t i = next_;
        slots_[i] = c;
        next_ = (next_ + 1) % kSlots;
        return i;
    }

    // Number of filled slots.
    std::size_t count() const
    {
        std::size_t n = 0;
        for (const auto& s : slots_)
            if (s.has_value())
                ++n;
        return n;
    }

    // The slot the next add() fills.
    std::size_t nextSlot() const { return next_; }

    // Puts back what a settings file held: the slots as they were, and the one add() fills next.
    // A `next` that is no slot (the file did not say, or said something silly) is where add() would
    // have gone anyway: the first empty slot, or the first one when every slot is full.
    void restore(const Slots& slots, std::size_t next)
    {
        slots_ = slots;
        if (next < kSlots)
        {
            next_ = next;
            return;
        }
        next_ = 0;
        for (std::size_t i = 0; i < kSlots; ++i)
            if (!slots_[i].has_value())
            {
                next_ = i;
                break;
            }
    }

    friend bool operator==(const CustomColors&, const CustomColors&) = default;

private:
    std::array<std::optional<Rgba8>, kSlots> slots_{};
    std::size_t next_ = 0;
};
