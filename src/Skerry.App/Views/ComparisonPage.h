#pragma once

#include "Slipway.Core/Domain/FolderPath.h"
#include "ViewModels/FolderTabs.h"
#include "Views/MarkedListView.xaml.h"

namespace skerry
{

// Lists what differs in two folders, and copies chosen entries from one to the other.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Control CreateComparisonPage(
    FolderTabs::Tab tab, slipway::FolderPath left, slipway::FolderPath right,
    winrt::Skerry::implementation::MarkedListView::Services services, std::function<void()> closePage);

} // namespace skerry
