#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/WindowParts.h"

namespace skerry
{

// The sections of the sidebar in the settings, to show, hide and arrange them, each with its options below.
// keepUpdated gets what has to run now, and again whenever the cloud services change.
void AddSidebarSections(winrt::Microsoft::UI::Xaml::Controls::StackPanel const& card, WindowParts& parts,
                        winrt::com_ptr<CloudFoldersViewModel> cloud, slipway::ErrorReporter& errors,
                        const std::function<void(std::function<void()> update)>& keepUpdated);

} // namespace skerry
