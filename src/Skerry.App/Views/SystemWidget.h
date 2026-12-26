#pragma once

#include "Domain/SystemOptions.h"
#include "Slipway/Composition/ErrorReporter.h"

namespace skerry
{

[[nodiscard]] const wchar_t* NameOf(SystemValue value);

// Fills rows, which lie in scroller, with the usage of the computer. They are up to date as long as they are
// on the screen. Otherwise nothing is read.
void ShowSystemValues(winrt::Microsoft::UI::Xaml::Controls::StackPanel const& rows,
                      winrt::Microsoft::UI::Xaml::Controls::ScrollView const& scroller,
                      const SystemOptions& options, slipway::ErrorReporter& errors);

} // namespace skerry
