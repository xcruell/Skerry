#pragma once

#include "Slipway/Controls/CollapsibleSections.h"
#include "ViewModels/MenuOptions.h"

namespace skerry
{

// The settings of the icons at the top of the context menu: whether there are any, which, and in which order.
void AddQuickActionsCard(winrt::Microsoft::UI::Xaml::Controls::Panel const& page, MenuOptions& menu,
                         slipway::CollapsibleSections& sections, slipway::ErrorReporter& errors);

} // namespace skerry
