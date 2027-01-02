#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "ViewModels/FileOperationsViewModel.h"

namespace skerry
{

struct DraggedFiles
{
    std::vector<std::wstring> paths;
    bool isSingleFolder{};
    // Programs such as WinRAR unpack the files only once the user lets go of them. Until then there are no
    // paths.
    bool arriveWithDrop{};
};

// What happens if the user lets go of the mouse button here.
struct DropOffer
{
    winrt::Windows::ApplicationModel::DataTransfer::DataPackageOperation operation;
    // Shown next to the mouse pointer.
    std::wstring caption;
    winrt::Microsoft::UI::Xaml::FrameworkElement target{nullptr};
    std::function<void()> accept;
    // For files that arrive with the drop. The other program keeps them as long as hold exists. Empty if such
    // files cannot be dropped here.
    std::function<void(slipway::Result<std::vector<std::wstring>> paths, std::shared_ptr<void> hold)>
        acceptArriving{};
};

// Empty if the files cannot be dropped at this place.
using FindDropOffer = std::function<std::optional<DropOffer>(
    winrt::Microsoft::UI::Xaml::DragEventArgs const& args, const DraggedFiles& files)>;

// Marks files that Skerry itself drags. They may be dropped anywhere in Skerry, even if other programs are
// only allowed to copy them.
void MarkAsOwn(winrt::Windows::ApplicationModel::DataTransfer::DataPackage const& data);

// What to report to Windows for the wanted operation. Empty if the program that drags the files forbids it.
[[nodiscard]] std::optional<winrt::Windows::ApplicationModel::DataTransfer::DataPackageOperation>
PermittedOperation(winrt::Microsoft::UI::Xaml::DragEventArgs const& args,
                   winrt::Windows::ApplicationModel::DataTransfer::DataPackageOperation wanted);

// Shows that the files cannot be dropped here. Without this, the caption of the last target would stay.
void RefuseDrop(winrt::Microsoft::UI::Xaml::DragEventArgs const& args);

// Copies or moves the files into folder. The habit of the user and the keys decide which.
[[nodiscard]] std::optional<DropOffer> OfferFolder(winrt::Microsoft::UI::Xaml::DragEventArgs const& args,
                                                   const DraggedFiles& files, const std::wstring& folder,
                                                   std::wstring_view folderName,
                                                   winrt::Microsoft::UI::Xaml::FrameworkElement const& target,
                                                   winrt::com_ptr<FileOperationsViewModel> operations);

// Lets area accept files, also from other programs. frame is laid around the target. It has to lie in a
// Canvas.
void EnableFileDrop(winrt::Microsoft::UI::Xaml::UIElement const& area,
                    winrt::Microsoft::UI::Xaml::FrameworkElement const& frame, slipway::ErrorReporter& errors,
                    FindDropOffer findOffer);

} // namespace skerry
