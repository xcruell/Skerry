#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Runs action when the middle mouse button is pressed on element. Users know it from the tabs of browsers.
void OnMiddleClick(
    winrt::Microsoft::UI::Xaml::UIElement const& element, ErrorReporter& errors,
    std::function<void(winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args)> action);

} // namespace skerry
