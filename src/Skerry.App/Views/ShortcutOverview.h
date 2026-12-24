#pragma once

#include "ViewModels/CommandRegistry.h"

namespace skerry
{

// Lists all keyboard shortcuts with what they do.
void ShowShortcuts(winrt::Microsoft::UI::Xaml::Controls::Panel const& panel, const CommandRegistry& commands);

} // namespace skerry
