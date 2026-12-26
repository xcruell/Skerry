#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Domain/EntryGrid.h"

namespace skerry
{

struct HubRectangleHost
{
    std::function<bool()> isWanted;
    // The user clicked beside the tiles, or begins to draw. With Ctrl, the selection stays.
    std::function<void(bool keepsSelection)> begin;
    // In the coordinates of the tiles.
    std::function<void(const EntryGrid::Rectangle& rectangle)> select;
};

// Lets the user draw a rectangle over the tiles of the hub, starting beside them. Only the part of area that
// scroller covers reacts. frame shows the rectangle, and has to lie in a Canvas that covers tiles.
void EnableHubRectangle(winrt::Microsoft::UI::Xaml::UIElement const& area,
                        winrt::Microsoft::UI::Xaml::UIElement const& scroller,
                        winrt::Microsoft::UI::Xaml::UIElement const& tiles,
                        winrt::Microsoft::UI::Xaml::FrameworkElement const& frame,
                        slipway::ErrorReporter& errors, HubRectangleHost host);

} // namespace skerry
