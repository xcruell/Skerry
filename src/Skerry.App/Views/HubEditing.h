#pragma once

#include "Controls/HubLayout.h"
#include "Themes/IconProvider.h"
#include "ViewModels/HubViewModel.h"

namespace skerry
{

// Lets the user move and resize the tiles of the hub, with the mouse or the keyboard. Changing the order in
// HubPlacement::InOrder is the task of TileReordering.
class HubEditing : public std::enable_shared_from_this<HubEditing>
{
public:
    using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;

    // outline shows where a tile goes. It has to lie in a Canvas that covers the tiles.
    HubEditing(winrt::com_ptr<HubViewModel> hub, winrt::com_ptr<HubLayout> layout, IconProvider& icons,
               FrameworkElement outline, ErrorReporter& errors);

    // Covers the tile with a frame that can be dragged, and disables what is below.
    [[nodiscard]] FrameworkElement Wrap(const HubViewModel::Tile& tile, FrameworkElement const& content);
    // Whether dragging this element changes the size of a tile.
    [[nodiscard]] static bool IsGrip(winrt::Microsoft::UI::Xaml::UIElement const& element);

private:
    using Thumb = winrt::Microsoft::UI::Xaml::Controls::Primitives::Thumb;

    // While the mouse button is down.
    struct Drag
    {
        double x{};
        double y{};
    };

    [[nodiscard]] Thumb CreateMover(const HubViewModel::Tile& tile, FrameworkElement const& frame);
    [[nodiscard]] Thumb CreateGrip(const HubViewModel::Tile& tile);
    void ConnectKeys(Thumb const& mover, const HubViewModel::Tile& tile);
    // Calls the first one for every movement, and the second one at the end.
    void ConnectDrag(Thumb const& thumb, std::function<void(Drag distance)> dragging,
                     std::function<void(Drag distance)> dropped, std::function<void()> finished);

    [[nodiscard]] HubPlace PlaceOf(const HubViewModel::Tile& tile) const;
    [[nodiscard]] HubPlace PlaceAfter(const HubViewModel::Tile& tile, Drag distance) const;
    [[nodiscard]] HubSpan SpanAfter(const HubViewModel::Tile& tile, Drag distance) const;
    void ShowOutline(const HubViewModel::Tile& tile, HubPlace place, HubSpan span) const;
    void HideOutline() const;

    winrt::com_ptr<HubViewModel> m_hub;
    winrt::com_ptr<HubLayout> m_layout;
    IconProvider& m_icons;
    FrameworkElement m_outline;
    ErrorReporter& m_errors;
};

} // namespace skerry
