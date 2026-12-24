#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Closes a page such as the settings with its button or Esc.
void EnablePageClosing(winrt::Microsoft::UI::Xaml::UIElement const& page,
                       winrt::Microsoft::UI::Xaml::Controls::Button const& button, ErrorReporter& errors,
                       std::function<void()> close);

} // namespace skerry
