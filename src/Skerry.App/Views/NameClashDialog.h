#pragma once

#include "Slipway.Core/Operations/OperationControl.h"
#include "Slipway/Controls/Dialog.h"

namespace skerry
{

// Asks what to do with names that are already in use in folder. answer gets nothing if the user cancels.
void AskForNameClashes(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const std::wstring& folder,
                       std::vector<slipway::NameClash> clashes, slipway::DialogQueue& dialogs,
                       slipway::ErrorReporter& errors, slipway::OperationControl::Answer answer);

} // namespace skerry
