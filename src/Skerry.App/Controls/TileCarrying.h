#pragma once

#include "Slipway/Composition/ErrorReporter.h"

namespace skerry
{

// Lets the user drag a picture of an element of a repeater to another part of the window. Other programs do
// not notice, and files stay where they are. Positions are measured from the window.
struct TileCarrying
{
    using Point = winrt::Windows::Foundation::Point;

    // Asked when the drag begins.
    std::function<bool()> isWanted;
    // Without a position at the end.
    std::function<void(std::optional<Point> position)> moved;
    std::function<void(winrt::Microsoft::UI::Xaml::FrameworkElement const& tile, Point position)> dropped;
};
void EnableTileCarrying(winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles,
                        slipway::ErrorReporter& errors, TileCarrying actions);

} // namespace skerry
