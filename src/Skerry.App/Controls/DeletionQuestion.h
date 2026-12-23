#pragma once

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Warns that files will be gone for good. confirmed runs only if the user agrees. description is, for
// example, "„Text.txt“" or "3 Elemente".
winrt::fire_and_forget AskForPermanentDeletion(winrt::Microsoft::UI::Xaml::FrameworkElement owner,
                                               std::wstring description, ErrorReporter& errors,
                                               std::function<void()> confirmed);

} // namespace skerry
