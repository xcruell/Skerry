#pragma once

#include "Slipway/Controls/CommandMenu.h"
#include "ViewModels/CommandRegistry.h"

namespace skerry
{

// The short menu for one file or folder on a page that lists entries from many places. position is relative
// to owner. remove deletes the entry, and belongs to the page, because that has to change afterwards.
void ShowEntryMenu(const CommandRegistry& commands, const std::wstring& path, bool isFolder,
                   slipway::IconProvider& icons, slipway::ErrorReporter& errors,
                   winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                   std::optional<winrt::Windows::Foundation::Point> position,
                   const std::optional<slipway::Command>& remove = std::nullopt);

} // namespace skerry
