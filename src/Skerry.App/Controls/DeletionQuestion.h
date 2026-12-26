#pragma once

#include "Slipway/Controls/Dialog.h"

namespace skerry
{

// Warns that files will be gone for good. confirmed runs only if the user agrees. description is, for
// example, "“Text.txt”" or "3 items".
void AskForPermanentDeletion(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                             std::wstring_view description, slipway::DialogQueue& dialogs,
                             std::function<void()> confirmed);

} // namespace skerry
