#pragma once

#include "Slipway.Core/Platform/ShellThread.h"
#include "ViewModels/FolderTabs.h"
#include "Views/MarkedListView.xaml.h"

namespace skerry
{

// Lists what the user has deleted from all drives, brings it back or removes it for good. thread is for
// reading.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Control CreateRecycleBinPage(
    FolderTabs::Tab tab, slipway::ShellThread& thread,
    winrt::Skerry::implementation::MarkedListView::Services services, std::function<void()> closePage);

} // namespace skerry
