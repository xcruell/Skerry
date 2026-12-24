#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Shows the tooltip of owner as soon as the mouse is over it. WinUI has no setting for its delay.
void ShowInstantly(winrt::Microsoft::UI::Xaml::Controls::ToolTip const& toolTip,
                   winrt::Microsoft::UI::Xaml::UIElement const& owner, ErrorReporter& errors);

} // namespace skerry
