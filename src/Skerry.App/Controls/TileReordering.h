#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Lets the user arrange the elements of a repeater by dragging them, or with Ctrl+Shift+arrow keys. The
// element moves along immediately. move changes the position in the items of the repeater, finished runs once
// at the end.
void EnableTileReordering(winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles,
                          ErrorReporter& errors, std::function<void(int32_t from, int32_t to)> move,
                          std::function<void()> finished);

} // namespace skerry
