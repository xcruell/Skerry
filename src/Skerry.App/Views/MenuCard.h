#pragma once

#include "Slipway/Controls/CollapsibleSections.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Themes/IconProvider.h"
#include "ViewModels/MenuOptions.h"

namespace skerry
{

struct MenuCardServices
{
    MenuOptions& menu;
    slipway::CollapsibleSections& sections;
    slipway::WheelScrolling& scrolling;
    IconProvider& icons;
    slipway::ErrorReporter& errors;
};

// The settings of the context menu: which entries it has, and how they are arranged.
void AddMenuCard(winrt::Microsoft::UI::Xaml::Controls::Panel const& page, MenuCardServices services);

} // namespace skerry
