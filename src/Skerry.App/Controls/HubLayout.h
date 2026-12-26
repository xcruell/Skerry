#pragma once

#include "Domain/HubGrid.h"

namespace skerry
{

// Shows the tiles of a repeater in a HubGrid. All of them exist, because the hub never has thousands.
struct HubLayout : winrt::Microsoft::UI::Xaml::Controls::NonVirtualizingLayoutT<HubLayout>
{
    struct Content
    {
        // In their current order.
        std::vector<HubItem> items;
        HubPlacement placement{};
        // Of the cells, 1 is normal.
        double scale{1};
    };
    explicit HubLayout(std::function<Content()> content);

    // Where everything lies at the moment.
    [[nodiscard]] const HubGrid& Grid() const noexcept;
    // From one cell to the next.
    [[nodiscard]] double Step() const;

    // Where a new tile goes. position is measured from the first cell.
    [[nodiscard]] HubArrival ArrivalAt(winrt::Windows::Foundation::Point position) const;

    winrt::Windows::Foundation::Size MeasureOverride(
        winrt::Microsoft::UI::Xaml::Controls::NonVirtualizingLayoutContext const& context,
        winrt::Windows::Foundation::Size const& availableSize);
    winrt::Windows::Foundation::Size ArrangeOverride(
        winrt::Microsoft::UI::Xaml::Controls::NonVirtualizingLayoutContext const& context,
        winrt::Windows::Foundation::Size const& finalSize);

private:
    [[nodiscard]] static HubMeasures Measures(double scale);

    std::function<Content()> m_content;
    HubGrid m_grid;
    // What XAML has offered last.
    double m_width{};
};

} // namespace skerry
