#pragma once

#include "Domain/EntryGrid.h"

namespace skerry
{

// The direct child of the repeater that contains source, or is source itself. Null if there is none.
[[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement FindElementOf(
    winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& repeater,
    winrt::Windows::Foundation::IInspectable const& source);

// The index of the visible entry at a position inside of the repeater. -1 if there is none.
[[nodiscard]] int32_t FindIndexAt(winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& repeater,
                                  winrt::Windows::Foundation::Point position);

// Where the entries lie. Expects all of them to have the same size. Empty if none is visible.
[[nodiscard]] EntryGrid MeasureGrid(winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& repeater);

void SelectOnly(winrt::Microsoft::UI::Xaml::Controls::ItemsView const& list, int32_t index);

} // namespace skerry
