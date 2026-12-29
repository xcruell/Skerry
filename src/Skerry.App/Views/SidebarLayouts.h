#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "ViewModels/SidebarViewModel.h"

namespace skerry
{

// How each section of the sidebar shows its entries, for the settings.
void AddSidebarLayouts(winrt::Microsoft::UI::Xaml::Controls::StackPanel const& card,
                       winrt::com_ptr<SidebarViewModel> sidebar, slipway::ErrorReporter& errors);

} // namespace skerry
