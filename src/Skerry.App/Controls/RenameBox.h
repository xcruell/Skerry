#pragma once

#include "Slipway/Composition/ErrorReporter.h"

namespace skerry
{

// Asks for a new name next to an entry. Enter and clicking elsewhere accept it, Esc does not. accept receives
// only names that Windows allows, or several folders within each other, such as "a/b", if takesPath.
void ShowRenameBox(winrt::Microsoft::UI::Xaml::FrameworkElement const& entry, const std::wstring& name,
                   bool isFolder, bool takesPath, slipway::ErrorReporter& errors,
                   std::function<void(std::wstring newName)> accept, std::function<void()> closed);

} // namespace skerry
