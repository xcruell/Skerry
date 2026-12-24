#pragma once

#include "Controls/Dialog.h"
#include "ViewModels/HubViewModel.h"

namespace skerry
{

// Asks for the name of a tile, and for the address of a website, whose name is suggested. saved gets the item
// with the answers, and does not run if the user cancels.
void AskForHubItem(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, HubItem item,
                   winrt::com_ptr<HubViewModel> hub, DialogQueue& dialogs, ErrorReporter& errors,
                   std::function<void(HubItem item)> saved);

} // namespace skerry
