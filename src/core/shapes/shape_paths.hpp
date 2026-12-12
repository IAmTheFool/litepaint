#pragma once
#include <array>

// The outlines as data, on a unit box: x and y run from 0 to kUnit, y downward.
// Each outline is ONE closed contour. A straight corner is a `L`ine to a point; a
// curve is a `C`ubic Bezier with two control points. The first node only says
// where the contour starts, and it closes back there by itself.
namespace shapes
{
inline constexpr int kUnit = 1000;

struct UnitPoint
{
    int x = 0, y = 0;
};

struct Node
{
    bool curve = false;
    UnitPoint c1, c2, to; // c1 and c2 only for a curve
};

constexpr Node L(int x, int y) { return Node{false, {}, {}, {x, y}}; }
constexpr Node C(int ax, int ay, int bx, int by, int x, int y) { return Node{true, {ax, ay}, {bx, by}, {x, y}}; }

// Only the icon of the oval uses this: the picture's oval is rasterized exactly.
inline constexpr std::array kOval{L(1000, 500), C(1000, 776, 776, 1000, 500, 1000), C(224, 1000, 0, 776, 0, 500),
                                  C(0, 224, 224, 0, 500, 0), C(776, 0, 1000, 224, 1000, 500)};
inline constexpr std::array kRectangle{L(0, 0), L(1000, 0), L(1000, 1000), L(0, 1000)};
inline constexpr std::array kTriangle{L(500, 0), L(1000, 1000), L(0, 1000)};
inline constexpr std::array kRightTriangle{L(0, 0), L(1000, 1000), L(0, 1000)};
inline constexpr std::array kDiamond{L(500, 0), L(1000, 500), L(500, 1000), L(0, 500)};
inline constexpr std::array kPentagon{L(500, 0), L(1000, 382), L(809, 1000), L(191, 1000), L(0, 382)};
inline constexpr std::array kHexagon{L(500, 0), L(1000, 250), L(1000, 750), L(500, 1000), L(0, 750), L(0, 250)};

inline constexpr std::array kRightArrow{L(0, 250), L(500, 250), L(500, 0), L(1000, 500),
                                        L(500, 1000), L(500, 750), L(0, 750)};
inline constexpr std::array kLeftArrow{L(1000, 250), L(500, 250), L(500, 0), L(0, 500),
                                       L(500, 1000), L(500, 750), L(1000, 750)};
inline constexpr std::array kUpArrow{L(250, 1000), L(250, 500), L(0, 500), L(500, 0),
                                     L(1000, 500), L(750, 500), L(750, 1000)};
inline constexpr std::array kDownArrow{L(250, 0), L(250, 500), L(0, 500), L(500, 1000),
                                       L(1000, 500), L(750, 500), L(750, 0)};

inline constexpr std::array kStar4{L(500, 0), L(625, 375), L(1000, 500), L(625, 625),
                                   L(500, 1000), L(375, 625), L(0, 500), L(375, 375)};
inline constexpr std::array kStar5{L(500, 0), L(618, 382), L(1000, 382), L(691, 618), L(809, 1000),
                                   L(500, 764), L(191, 1000), L(309, 618), L(0, 382), L(382, 382)};
inline constexpr std::array kStar6{L(500, 0), L(667, 250), L(1000, 250), L(833, 500), L(1000, 750), L(667, 750),
                                   L(500, 1000), L(333, 750), L(0, 750), L(167, 500), L(0, 250), L(333, 250)};

inline constexpr std::array kRoundedCallout{
    L(80, 0), L(920, 0), C(964, 0, 1000, 36, 1000, 80), L(1000, 640), C(1000, 684, 964, 720, 920, 720),
    L(450, 720), L(200, 1000), L(250, 720), L(80, 720), C(36, 720, 0, 684, 0, 640), L(0, 80),
    C(0, 36, 36, 0, 80, 0)};
inline constexpr std::array kOvalCallout{
    L(0, 390), C(0, 175, 224, 0, 500, 0), C(776, 0, 1000, 175, 1000, 390), C(1000, 605, 776, 780, 500, 780),
    C(450, 780, 400, 773, 360, 765), L(170, 1000), L(210, 715), C(80, 645, 0, 525, 0, 390)};
inline constexpr std::array kCloudCallout{
    L(130, 250), C(150, 60, 340, 20, 430, 110), C(460, 40, 520, 0, 590, 0), C(670, 0, 730, 40, 750, 120),
    C(890, 80, 1000, 190, 1000, 290), C(1000, 350, 970, 410, 920, 430), C(990, 480, 1000, 700, 760, 640),
    C(700, 790, 500, 800, 430, 690), L(180, 1000), L(270, 660), C(150, 720, 40, 640, 60, 520),
    C(20, 500, 0, 450, 0, 390), C(0, 310, 60, 250, 130, 250)};

inline constexpr std::array kHeart{
    L(500, 250), C(500, 100, 620, 0, 750, 0), C(890, 0, 1000, 120, 1000, 290), C(1000, 560, 700, 760, 500, 1000),
    C(300, 760, 0, 560, 0, 290), C(0, 120, 110, 0, 250, 0), C(380, 0, 500, 100, 500, 250)};
inline constexpr std::array kLightning{L(385, 0), L(630, 270), L(550, 310), L(790, 540), L(700, 580), L(1000, 1000),
                                       L(450, 665), L(560, 615), L(220, 450), L(355, 380), L(0, 180)};
} // namespace shapes
