#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// A row with a name and a switch. change runs when the user turns it on or off.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton CreateSwitchButton(
    winrt::hstring const& name, bool isOn, ErrorReporter& errors, std::function<void(bool isOn)> change);

} // namespace skerry
