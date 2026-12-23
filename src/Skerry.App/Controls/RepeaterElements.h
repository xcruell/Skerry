#pragma once

namespace skerry
{

// The direct child of the repeater that contains source, or is source itself. Null if there is none.
[[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement FindElementOf(
    winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& repeater,
    winrt::Windows::Foundation::IInspectable const& source);

// The index of the visible entry at a position inside of the repeater. -1 if there is none.
[[nodiscard]] int32_t FindIndexAt(winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& repeater,
                                  winrt::Windows::Foundation::Point position);

} // namespace skerry
