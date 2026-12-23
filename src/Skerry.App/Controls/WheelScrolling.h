#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Replaces how a ScrollView reacts to the mouse wheel. By default WinUI moves only about 38 units per notch
// and takes a quarter of a second for it, which feels sluggish. This follows the Windows settings and is
// quicker. view keeps the handlers alive, errors has to outlive it.
void EnableQuickWheelScrolling(winrt::Microsoft::UI::Xaml::Controls::ScrollView const& view,
                               ErrorReporter& errors);

} // namespace skerry
