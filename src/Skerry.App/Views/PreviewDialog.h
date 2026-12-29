#pragma once

#include "Composition/UserSettings.h"
#include "Slipway/Controls/Dialog.h"
#include "ViewModels/FilePreview.h"

namespace skerry
{

struct PreviewedFile
{
    std::wstring path;
    slipway::FileItem item;
};

struct PreviewServices
{
    FilePreview& previews;
    UserSettings& settings;
    IconProvider& icons;
    slipway::DialogQueue& dialogs;
    slipway::ErrorReporter& errors;
};

// Shows a file in large until the user presses the space bar or Escape. step runs for the arrow keys with -1
// or 1, and returns the next file, or nothing at the end. closed runs once afterwards.
void ShowPreview(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, PreviewedFile file,
                 std::function<std::optional<PreviewedFile>(int direction)> step,
                 std::function<void()> closed, PreviewServices services);

} // namespace skerry
