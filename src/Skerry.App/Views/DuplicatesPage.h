#pragma once

#include "Slipway.Core/Domain/FolderPath.h"
#include "ViewModels/FolderTabs.h"
#include "Views/MarkedListView.xaml.h"

namespace skerry
{

// Lists files with the same content in everything below a folder. Of every group, one file always stays.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Control CreateDuplicatesPage(
    FolderTabs::Tab tab, slipway::FolderPath folder,
    winrt::Skerry::implementation::MarkedListView::Services services, std::function<void()> closePage);

} // namespace skerry
