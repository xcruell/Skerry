#pragma once

#include "Domain/EntryGrid.h"

namespace skerry
{

// Shows the entries of a repeater in an EntryGrid, and creates only the visible ones. The layouts of WinUI
// estimate the height of all entries from the visible ones. Every correction moves the visible area, and
// with sizes that change often this goes on until XAML gives up and ends the program. Here, no position
// depends on what is visible or on the content of the entries.
struct EntryGridLayout : winrt::Microsoft::UI::Xaml::Controls::VirtualizingLayoutT<EntryGridLayout>
{
    // scale is that of the screen.
    void Arrange(const GridMeasures& measures, double scale);

    // Where the entries lie since the last layout. Their number is that of the last layout as well.
    [[nodiscard]] const EntryGrid& Grid() const noexcept;

    winrt::Windows::Foundation::Size MeasureOverride(
        winrt::Microsoft::UI::Xaml::Controls::VirtualizingLayoutContext const& context,
        winrt::Windows::Foundation::Size const& availableSize);
    winrt::Windows::Foundation::Size ArrangeOverride(
        winrt::Microsoft::UI::Xaml::Controls::VirtualizingLayoutContext const& context,
        winrt::Windows::Foundation::Size const& finalSize);
    // The repeater calls it when it gets another list.
    void OnItemsChangedCore(
        winrt::Microsoft::UI::Xaml::Controls::VirtualizingLayoutContext const& context,
        winrt::Windows::Foundation::IInspectable const& source,
        winrt::Microsoft::UI::Xaml::Interop::NotifyCollectionChangedEventArgs const& args);

private:
    GridMeasures m_measures;
    double m_scale{1};
    EntryGrid m_grid;
    // The entries that the last measuring has created, and their elements.
    std::vector<int> m_shown;
    std::vector<winrt::Microsoft::UI::Xaml::UIElement> m_elements;
};

} // namespace skerry
