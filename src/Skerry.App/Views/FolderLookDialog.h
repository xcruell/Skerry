#pragma once

#include "Controls/Dialog.h"
#include "Shell/FileChooser.h"
#include "ViewModels/FolderLooks.h"

namespace skerry
{

// Lets the user choose color, symbol or an own image for the icon of a folder.
void AskForFolderLook(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const std::wstring& path,
                      FolderLooks& looks, IconProvider& icons, const IconStore& store,
                      const FileChooser& chooser, DialogQueue& dialogs, ErrorReporter& errors);

} // namespace skerry
