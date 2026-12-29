#include "pch.h"
#include "Controls/FileDrag.h"

#include "Domain/DropAction.h"
#include "Language/Texts.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Windows::ApplicationModel::DataTransfer;
using namespace winrt::Windows::Storage;
using winrt::Windows::Foundation::IInspectable;

namespace
{

constexpr const wchar_t* ErrorContext = L"Drag and drop";
constexpr const wchar_t* OwnFilesFormat = L"Skerry.Files";

// The state of one area, shared by its event handlers.
struct FileDrop
{
    FrameworkElement frame{nullptr};
    FindDropOffer findOffer;
    // Empty until the other program has handed over the files.
    std::optional<DraggedFiles> files;
    // Goes up whenever a drag enters or leaves. Files that arrive after that are outdated.
    uint64_t version{};
};

void HideFrame(const FileDrop& drop)
{
    drop.frame.Visibility(Visibility::Collapsed);
}

void ShowFrame(const FileDrop& drop, FrameworkElement const& target)
{
    const auto canvas = drop.frame.Parent().as<FrameworkElement>();
    const auto bounds = target.TransformToVisual(canvas).TransformBounds(
        {0, 0, static_cast<float>(target.ActualWidth()), static_cast<float>(target.ActualHeight())});
    // Targets at the edge may be scrolled out of view in part.
    const double left = std::max(0.0, static_cast<double>(bounds.X));
    const double top = std::max(0.0, static_cast<double>(bounds.Y));
    const double right = std::min(canvas.ActualWidth(), static_cast<double>(bounds.X) + bounds.Width);
    const double bottom = std::min(canvas.ActualHeight(), static_cast<double>(bounds.Y) + bounds.Height);
    Controls::Canvas::SetLeft(drop.frame, left);
    Controls::Canvas::SetTop(drop.frame, top);
    drop.frame.Width(std::max(0.0, right - left));
    drop.frame.Height(std::max(0.0, bottom - top));
    drop.frame.Visibility(Visibility::Visible);
}

winrt::fire_and_forget ReadFiles(std::shared_ptr<FileDrop> drop, DragEventArgs args,
                                 slipway::ErrorReporter& errors)
{
    const auto deferral = args.GetDeferral();
    const auto complete = wil::scope_exit([&] { deferral.Complete(); });
    try
    {
        const uint64_t version = drop->version;
        const auto items = co_await args.DataView().GetStorageItemsAsync();
        DraggedFiles files;
        for (const auto& item : items)
        {
            // Files that exist only inside of another program, such as mail attachments, have no path.
            if (!item.Path().empty())
            {
                files.paths.emplace_back(item.Path());
            }
        }
        files.isSingleFolder = items.Size() == 1 && items.GetAt(0).IsOfType(StorageItemTypes::Folder);
        if (version == drop->version)
        {
            drop->files = std::move(files);
        }
    }
    catch (...)
    {
        errors.ReportCurrentException(ErrorContext);
    }
}

bool AreOwn(DragEventArgs const& args)
{
    return args.DataView().Contains(OwnFilesFormat);
}

} // namespace

void MarkAsOwn(DataPackage const& data)
{
    data.SetData(OwnFilesFormat, winrt::box_value(true));
}

std::optional<DataPackageOperation> PermittedOperation(DragEventArgs const& args, DataPackageOperation wanted)
{
    if ((args.AllowedOperations() & wanted) != DataPackageOperation::None)
    {
        return wanted;
    }
    // Windows only accepts what the drag allows. Skerry does the work itself, so the difference does not
    // matter.
    return AreOwn(args) ? std::optional{args.AllowedOperations()} : std::nullopt;
}

void RefuseDrop(DragEventArgs const& args)
{
    args.AcceptedOperation(DataPackageOperation::None);
    args.DragUIOverride().IsCaptionVisible(false);
    // Own files are usually just on their way to another place. That is no mistake.
    args.DragUIOverride().IsGlyphVisible(!AreOwn(args));
}

std::optional<DropOffer> OfferFolder(DragEventArgs const& args, const DraggedFiles& files,
                                     const std::wstring& folder, std::wstring_view folderName,
                                     FrameworkElement const& target,
                                     winrt::com_ptr<FileOperationsViewModel> operations)
{
    using winrt::Windows::ApplicationModel::DataTransfer::DragDrop::DragDropModifiers;
    const auto isDown = [&](DragDropModifiers key) {
        return (args.Modifiers() & key) != DragDropModifiers::None;
    };
    DropAction action = ChooseDropAction(files.paths, folder, isDown(DragDropModifiers::Control),
                                         isDown(DragDropModifiers::Shift), operations->Habit());
    if (action == DropAction::None)
    {
        return std::nullopt;
    }
    if (action == DropAction::Move && !PermittedOperation(args, DataPackageOperation::Move))
    {
        action = DropAction::Copy;
    }
    const bool isMove = action == DropAction::Move;
    const auto operation =
        PermittedOperation(args, isMove ? DataPackageOperation::Move : DataPackageOperation::Copy);
    if (!operation)
    {
        return std::nullopt;
    }
    return DropOffer{*operation,
                     isMove ? CurrentTexts().moveTo(folderName) : CurrentTexts().copyTo(folderName), target,
                     [operations = std::move(operations), paths = files.paths, folder, isMove] {
                         operations->Transfer(paths, folder, isMove);
                     }};
}

void EnableFileDrop(UIElement const& area, FrameworkElement const& frame, slipway::ErrorReporter& errors,
                    FindDropOffer findOffer)
{
    const auto drop = std::make_shared<FileDrop>();
    drop->frame = frame;
    drop->findOffer = std::move(findOffer);

    area.AllowDrop(true);
    area.DragEnter([drop, &errors](auto&&, DragEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            ++drop->version;
            drop->files.reset();
            if (args.DataView().Contains(StandardDataFormats::StorageItems()))
            {
                ReadFiles(drop, args, errors);
            }
        });
    });
    area.DragOver([drop, &errors](auto&&, DragEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            args.Handled(true);
            const auto offer = drop->files ? drop->findOffer(args, *drop->files) : std::nullopt;
            if (!offer)
            {
                RefuseDrop(args);
                HideFrame(*drop);
                return;
            }
            args.AcceptedOperation(offer->operation);
            args.DragUIOverride().Caption(offer->caption);
            args.DragUIOverride().IsCaptionVisible(true);
            // The symbol would show the reported operation, which can be another one for own files.
            args.DragUIOverride().IsGlyphVisible(!AreOwn(args));
            ShowFrame(*drop, offer->target);
        });
    });
    area.DragLeave([drop, &errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            ++drop->version;
            drop->files.reset();
            HideFrame(*drop);
        });
    });
    area.Drop([drop, &errors](auto&&, DragEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            args.Handled(true);
            // Skerry moves the files itself. If it reported a move, the other program would delete the
            // originals, possibly before they have arrived.
            args.AcceptedOperation(DataPackageOperation::None);
            HideFrame(*drop);
            ++drop->version;
            if (const auto files = std::exchange(drop->files, std::nullopt))
            {
                if (const auto offer = drop->findOffer(args, *files))
                {
                    offer->accept();
                }
            }
        });
    });
}

} // namespace skerry
