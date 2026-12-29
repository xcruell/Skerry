#pragma once

#include "Slipway/Controls/CommandMenu.h"
#include "ViewModels/CommandRegistry.h"

namespace skerry
{

// The short menu for one file or folder on a page that lists entries from many places. position is relative
// to owner.
void ShowEntryMenu(const CommandRegistry& commands, const std::wstring& path, bool isFolder,
                   slipway::IconProvider& icons, slipway::ErrorReporter& errors,
                   winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                   std::optional<winrt::Windows::Foundation::Point> position);

} // namespace skerry
