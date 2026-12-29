#pragma once

#include "Shell/DriveConnections.h"
#include "Slipway/Controls/Dialog.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// Asks for the address and the letter of a network drive. chosen does not run if the user cancels.
void AskForNetworkDrive(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, IconProvider& icons,
                        slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
                        std::function<void(NetworkDrive drive)> chosen);

} // namespace skerry
