#pragma once

#include "Slipway/Controls/Dialog.h"
#include "Slipway/Files/FileChooser.h"
#include "ViewModels/FolderLooks.h"

namespace skerry
{

// Lets the user choose color, symbol or an own image for the icon of a folder.
void AskForFolderLook(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const std::wstring& path,
                      FolderLooks& looks, IconProvider& icons, const slipway::IconStore& store,
                      const slipway::FileChooser& chooser, slipway::DialogQueue& dialogs,
                      slipway::ErrorReporter& errors);

} // namespace skerry
