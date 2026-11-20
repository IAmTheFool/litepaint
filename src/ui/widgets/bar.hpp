#pragma once
#include "liteui.hpp"

// An empty dark horizontal bar of fixed height; panels fill it with children.
inline View makeBar(float height)
{
    View bar;
    bar.style.direction = FlexDirection::Row;
    bar.style.alignItems = Align::Center;
    bar.style.gap = 10;
    bar.style.width = Size::full();
    bar.style.height = Size::pixel(height);
    bar.style.flexShrink = 0;
    bar.style.padding = EdgeInsets{0, 12, 0, 12};
    bar.style.backgroundColor = Color{45, 45, 48};
    return bar;
}
