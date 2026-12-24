#pragma once

#include "Composition/ErrorReporter.h"
#include "ViewModels/ViewOptions.h"

namespace skerry
{

// Ctrl and the mouse wheel over area change the size. options has to outlive it.
void EnableWheelSizing(winrt::Microsoft::UI::Xaml::UIElement const& area, ViewOptions& options, SizeKind kind,
                       ErrorReporter& errors);

} // namespace skerry
