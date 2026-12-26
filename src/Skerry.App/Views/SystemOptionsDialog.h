#pragma once

#include "Domain/SystemOptions.h"
#include "Slipway/Controls/Dialog.h"

namespace skerry
{

// Asks what a system widget shows. graphicsCards are the names of all that the computer has. saved does not
// run if the user cancels.
void AskForSystemOptions(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, SystemOptions options,
                         const std::vector<std::wstring>& graphicsCards, slipway::DialogQueue& dialogs,
                         slipway::ErrorReporter& errors, std::function<void(SystemOptions options)> saved);

} // namespace skerry
