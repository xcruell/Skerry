#pragma once

#include "Controls/Dialog.h"
#include "ViewModels/FileOperationsViewModel.h"

namespace skerry
{

// Asks how several entries should be named, and shows the result before anything happens.
void AskForNames(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                 FileOperationsViewModel::RenameBatch batch, DialogQueue& dialogs, ErrorReporter& errors,
                 std::function<void(std::vector<Renaming> renamings)> confirmed);

} // namespace skerry
