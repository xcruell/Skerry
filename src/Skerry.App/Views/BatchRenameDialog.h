#pragma once

#include "Slipway/Controls/Dialog.h"
#include "ViewModels/FileOperationsViewModel.h"

namespace skerry
{

// Asks how several entries should be named, and shows the result before anything happens.
void AskForNames(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                 FileOperationsViewModel::RenameBatch batch, slipway::DialogQueue& dialogs,
                 slipway::ErrorReporter& errors,
                 std::function<void(std::vector<slipway::Renaming> renamings)> confirmed);

} // namespace skerry
