#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// The shapes the Shape tool draws: the box-dragged ones of Paint's gallery. (Line is
// its own tool; Curve and Polygon are built click by click and are tools too.)
// Add a shape before `Count`, give it a name here and an outline in shape_catalog.hpp.
enum class ShapeKind : std::uint8_t
{
    Oval, Rectangle, RoundedRectangle, Triangle, RightTriangle, Diamond, Pentagon, Hexagon,
    RightArrow, LeftArrow, UpArrow, DownArrow, FourPointStar, FivePointStar, SixPointStar,
    RoundedCallout, OvalCallout, CloudCallout, Heart, Lightning,
    Count, // not a shape: how many there are
};

inline constexpr std::size_t kShapeCount = static_cast<std::size_t>(ShapeKind::Count);

inline constexpr std::array<const char*, kShapeCount> kShapeNames{
    "Oval", "Rectangle", "Rounded rectangle", "Triangle", "Right triangle", "Diamond", "Pentagon",
    "Hexagon", "Right arrow", "Left arrow", "Up arrow", "Down arrow", "Four-point star",
    "Five-point star", "Six-point star", "Rounded callout", "Oval callout", "Cloud callout",
    "Heart", "Lightning bolt"};

constexpr const char* shapeName(ShapeKind k)
{
    const auto i = static_cast<std::size_t>(k);
    return i < kShapeCount ? kShapeNames[i] : "";
}

// How the Shape tool draws (read at the press).
struct ShapeOptions
{
    ShapeKind kind = ShapeKind::Rectangle;
    bool outline = true; // in the pressing button's color
    bool fill = false;   // in the other button's color
};
