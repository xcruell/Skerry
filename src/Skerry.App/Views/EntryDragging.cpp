#include "pch.h"
#include "Views/EntryDragging.h"

#include "Controls/FileDrag.h"
#include "Slipway/Controls/RepeaterElements.h"
#include "Language/Texts.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Windows::Storage;
using winrt::Windows::ApplicationModel::DataTransfer::DataPackageOperation;
using winrt::Windows::Foundation::IAsyncOperation;

namespace
{

bool IsOnName(UIElement const& entry, ViewMode mode, Input::PointerRoutedEventArgs const& args)
{
    if (mode == ViewMode::Tiles)
    {
        return true;
    }
    // In rows, most of the space is empty. The first text is the name.
    for (const auto& child : entry.as<ItemContainer>().Child().as<Grid>().Children())
    {
        if (const auto name = child.try_as<TextBlock>())
        {
            return args.GetCurrentPoint(name).Position().X <= name.DesiredSize().Width;
        }
    }
    return true;
}

struct DraggedEntry
{
    std::wstring path;
    bool isFolder;
};

// The Windows Explorer shows a menu if it may choose between several operations: WinUI does not tell it that
// the left button was used.
DataPackageOperation OperationsFor(OutsideDrop drop)
{
    switch (drop)
    {
    case OutsideDrop::Copy:
        return DataPackageOperation::Copy;
    case OutsideDrop::Move:
        return DataPackageOperation::Move;
    case OutsideDrop::Ask:
        return DataPackageOperation::Copy | DataPackageOperation::Move | DataPackageOperation::Link;
    }
    FAIL_FAST();
}

// Other programs receive the files as objects of Windows, which takes a moment. WinUI waits for it.
winrt::fire_and_forget ProvideFiles(DragStartingEventArgs args, std::vector<DraggedEntry> entries,
                                    winrt::com_ptr<FolderViewModel> folder,
                                    std::shared_ptr<slipway::DragPicture> picture,
                                    slipway::ErrorReporter& errors)
{
    const auto deferral = args.GetDeferral();
    const auto complete = wil::scope_exit([&] { deferral.Complete(); });
    try
    {
        // All at once, because one after the other would be slow for many files.
        std::vector<IAsyncOperation<StorageFolder>> folders;
        std::vector<IAsyncOperation<StorageFile>> files;
        for (const DraggedEntry& entry : entries)
        {
            if (entry.isFolder)
            {
                folders.push_back(StorageFolder::GetFolderFromPathAsync(entry.path));
            }
            else
            {
                files.push_back(StorageFile::GetFileFromPathAsync(entry.path));
            }
        }
        const auto items = winrt::single_threaded_vector<IStorageItem>();
        for (const auto& operation : folders)
        {
            items.Append(co_await operation);
        }
        for (const auto& operation : files)
        {
            items.Append(co_await operation);
        }
        args.Data().SetStorageItems(items, false);
        MarkAsOwn(args.Data());
    }
    catch (const winrt::hresult_error& error)
    {
        // For example because another program has deleted the file in the meantime.
        args.Cancel(true);
        errors.Guard(L"Dragging", [&] {
            picture->Remove();
            folder->ShowNotice(std::format(L"{} {}", CurrentTexts().draggingFailed(),
                                           slipway::FileError::FromHresult(error.code(), {}).Message()));
        });
    }
    catch (...)
    {
        args.Cancel(true);
        errors.ReportCurrentException(L"Dragging");
        errors.Guard(L"Dragging", [&] { picture->Remove(); });
    }
}

} // namespace

EntryDragging::EntryDragging(FolderTabs::Tab tab, ItemsView list, const UserSettings& settings,
                             slipway::ErrorReporter& errors)
    : m_tab{std::move(tab)}, m_list{std::move(list)}, m_settings{settings}, m_errors{errors}
{
}

void EntryDragging::Prepare(ItemsRepeater const& entries, ViewMode mode,
                            Input::PointerRoutedEventArgs const& args)
{
    m_mouse = args.GetCurrentPoint(m_list.XamlRoot().Content()).Position();
    if (args.GetCurrentPoint(m_list).Properties().IsLeftButtonPressed())
    {
        return;
    }
    if (const auto entry = slipway::FindElementOf(entries, args.OriginalSource()))
    {
        entry.CanDrag(m_list.IsSelected(entries.GetElementIndex(entry)) || IsOnName(entry, mode, args));
    }
}

void EntryDragging::Start(UIElement const& entry, DragStartingEventArgs const& args)
{
    m_errors.Guard(L"Dragging", [&] {
        const auto item = entry.as<FrameworkElement>().Tag().try_as<winrt::Skerry::FileItemViewModel>();
        // A double click opens the folder while the button is still down. Moving the mouse then drags an
        // entry that is no longer shown.
        uint32_t index = 0;
        if (!item || !m_tab->folder->Items().IndexOf(item, index))
        {
            args.Cancel(true);
            return;
        }
        if (!m_list.IsSelected(static_cast<int32_t>(index)))
        {
            slipway::SelectOnly(m_list, static_cast<int32_t>(index));
        }
        // Not the drag and drop of Windows itself: WinUI receives the mouse in a way that it does not
        // understand, and the window would freeze until the button is released.
        std::vector<DraggedEntry> entries;
        for (const auto& selected : m_list.SelectedItems())
        {
            const auto file = selected.as<winrt::Skerry::FileItemViewModel>();
            entries.push_back({m_tab->folder->PathOf(file), file.IsFolder()});
        }
        // Another program must not move a whole share.
        const bool hasRoot = std::ranges::any_of(entries, slipway::IsRoot, &DraggedEntry::path);
        // Before waiting for the files: WinUI reads this as soon as this function returns.
        args.AllowedOperations(hasRoot ? DataPackageOperation::Copy
                                       : OperationsFor(m_settings.Current().outsideDrop));
        m_picture = std::make_shared<slipway::DragPicture>(entry, m_mouse, m_errors);
        ProvideFiles(args, std::move(entries), m_tab->folder, m_picture, m_errors);
    });
}

} // namespace skerry
