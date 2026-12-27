#pragma once

#include "Slipway/Controls/Dialog.h"
#include "ViewModels/EntryProperties.h"

namespace skerry
{

// Shows what is known about files and folders. owner lies in the window that shows the dialog.
void ShowProperties(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                    const EntryProperties::Request& request, EntryProperties& properties,
                    slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors);

} // namespace skerry
