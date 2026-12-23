#include "pch.h"
#include "ViewModels/SidebarViewModel.h"

#include "Platform/KnownFolders.h"
#include "ViewModels/DriveViewModel.h"
#include "ViewModels/PinnedFolderViewModel.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;
using winrt::Windows::Foundation::IInspectable;
using DriveImplementation = winrt::Skerry::implementation::DriveViewModel;
using FolderImplementation = winrt::Skerry::implementation::PinnedFolderViewModel;

namespace
{

constexpr const wchar_t* ErrorContext = L"Seitenleiste";

} // namespace

SidebarViewModel::SidebarViewModel(QuickAccessService& quickAccess, IconProvider& icons,
                                   UserSettings& settings, ErrorReporter& errors)
    : m_quickAccess{quickAccess}, m_icons{icons}, m_settings{settings}, m_errors{errors},
      m_dispatcher{DispatcherQueue::GetForCurrentThread()},
      m_pinnedFolders{winrt::single_threaded_observable_vector<IInspectable>()},
      m_drives{winrt::single_threaded_observable_vector<IInspectable>()}
{
}

SidebarViewModel::ItemList SidebarViewModel::PinnedFolders() const
{
    return m_pinnedFolders;
}

SidebarViewModel::ItemList SidebarViewModel::Drives() const
{
    return m_drives;
}

void SidebarViewModel::Refresh()
{
    RefreshPinnedFolders();
    RefreshDrives();
}

void SidebarViewModel::MovePinnedFolder(uint32_t from, uint32_t to)
{
    const auto entry = m_pinnedFolders.GetAt(from);
    m_pinnedFolders.RemoveAt(from);
    m_pinnedFolders.InsertAt(to, entry);

    PinnedFolder folder = std::move(m_shownFolders.at(from));
    m_shownFolders.erase(m_shownFolders.begin() + from);
    m_shownFolders.insert(m_shownFolders.begin() + to, std::move(folder));
}

void SidebarViewModel::SavePinnedFolderOrder()
{
    std::vector<std::wstring> order;
    for (const PinnedFolder& folder : m_shownFolders)
    {
        order.push_back(folder.path);
    }
    m_settings.Change([&order](Settings& settings) { settings.pinnedFolderOrder = std::move(order); });
}

void SidebarViewModel::PinFolder(std::wstring path)
{
    m_quickAccess.Pin(std::move(path), RefreshAfterChange());
}

void SidebarViewModel::UnpinFolder(std::wstring path)
{
    m_quickAccess.Unpin(std::move(path), RefreshAfterChange());
}

bool SidebarViewModel::IsPinned(const std::wstring& path) const
{
    return std::ranges::any_of(m_shownFolders, [&](const PinnedFolder& folder) {
        return CompareStringOrdinal(folder.path.c_str(), -1, path.c_str(), -1, TRUE) == CSTR_EQUAL;
    });
}

QuickAccessService::ChangeCompletion SidebarViewModel::RefreshAfterChange()
{
    return [weakSelf = get_weak(), dispatcher = m_dispatcher](std::optional<FileError> error) {
        // False only if the window has been closed in the meantime.
        static_cast<void>(dispatcher.TryEnqueue([weakSelf, error] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext, [&] {
                    if (error)
                    {
                        self->m_errors.Report(ErrorContext, error->Message());
                    }
                    self->RefreshPinnedFolders();
                });
            }
        }));
    };
}

void SidebarViewModel::ShowCurrentFolder(const std::wstring& path)
{
    m_currentPath = path;
    for (const auto& entry : m_pinnedFolders)
    {
        const auto folder =
            winrt::get_self<FolderImplementation>(entry.as<winrt::Skerry::PinnedFolderViewModel>());
        folder->IsCurrent(CompareStringOrdinal(folder->Path().c_str(), -1, path.c_str(), -1, TRUE) ==
                          CSTR_EQUAL);
    }
}

void SidebarViewModel::RefreshPinnedFolders()
{
    if (std::exchange(m_isReadingFolders, true))
    {
        return;
    }
    m_quickAccess.ReadPinnedFolders(
        [weakSelf = get_weak(), dispatcher = m_dispatcher](PinnedFoldersResult result) {
            // False only if the window has been closed in the meantime.
            static_cast<void>(dispatcher.TryEnqueue([weakSelf, result = std::move(result)] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] { self->ShowPinnedFolders(result); });
                }
            }));
        });
}

void SidebarViewModel::ShowPinnedFolders(const PinnedFoldersResult& result)
{
    m_isReadingFolders = false;
    if (!result.HasValue())
    {
        m_errors.Report(ErrorContext, result.Error().Message());
        return;
    }
    auto folders = Arrange(result.Value(), m_settings.Current().pinnedFolderOrder);
    if (folders == m_shownFolders)
    {
        return;
    }
    m_shownFolders = std::move(folders);
    m_pinnedFolders.Clear();
    for (const PinnedFolder& folder : m_shownFolders)
    {
        m_pinnedFolders.Append(winrt::make<FolderImplementation>(folder, IconFor(folder)));
    }
    ShowCurrentFolder(m_currentPath);
}

IconProvider::ImageSource SidebarViewModel::IconFor(const PinnedFolder& folder)
{
    const auto special = IdentifySpecialFolder(folder.path);
    if (!special)
    {
        return m_icons.Get(Icon::Folder);
    }
    switch (*special)
    {
    case SpecialFolder::Home:
        return m_icons.Get(Icon::Home);
    case SpecialFolder::Desktop:
        return m_icons.Get(Icon::Desktop);
    case SpecialFolder::Documents:
        return m_icons.Get(Icon::Documents);
    case SpecialFolder::Downloads:
        return m_icons.Get(Icon::Downloads);
    case SpecialFolder::Music:
        return m_icons.Get(Icon::Music);
    case SpecialFolder::Pictures:
        return m_icons.Get(Icon::Pictures);
    case SpecialFolder::Videos:
        return m_icons.Get(Icon::Videos);
    }
    FAIL_FAST();
}

void SidebarViewModel::RefreshDrives()
{
    auto drives = ListDrives();
    if (drives != m_shownDrives)
    {
        m_shownDrives = std::move(drives);
        m_drives.Clear();
        for (const Drive& drive : m_shownDrives)
        {
            const Icon icon = drive.kind == DriveKind::Network ? Icon::NetworkDrive : Icon::LocalDrive;
            m_drives.Append(winrt::make<DriveImplementation>(drive, m_icons.Get(icon)));
        }
    }
    for (const Drive& drive : m_shownDrives)
    {
        if (std::ranges::find(m_drivesBeingRead, drive) == m_drivesBeingRead.end())
        {
            m_drivesBeingRead.push_back(drive);
            ReadSpaceInBackground(get_weak(), m_dispatcher, drive);
        }
    }
}

winrt::fire_and_forget SidebarViewModel::ReadSpaceInBackground(winrt::weak_ref<SidebarViewModel> weakSelf,
                                                               DispatcherQueue dispatcher, Drive drive)
{
    co_await winrt::resume_background();

    std::optional<Result<DriveSpace>> space;
    std::exception_ptr unexpectedError;
    try
    {
        space = ReadDriveSpace(drive);
    }
    catch (...)
    {
        // Reported on the UI thread, by the guard below.
        unexpectedError = std::current_exception();
    }
    // False only if the window has been closed in the meantime.
    static_cast<void>(dispatcher.TryEnqueue([weakSelf, drive, space, unexpectedError] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(ErrorContext, [&] {
                std::erase(self->m_drivesBeingRead, drive);
                if (unexpectedError)
                {
                    std::rethrow_exception(unexpectedError);
                }
                self->ShowSpace(drive, space.value());
            });
        }
    }));
}

void SidebarViewModel::ShowSpace(const Drive& drive, const Result<DriveSpace>& space)
{
    for (const auto& entry : m_drives)
    {
        const auto shown = winrt::get_self<DriveImplementation>(entry.as<winrt::Skerry::DriveViewModel>());
        if (shown->Drive() == drive)
        {
            shown->ShowSpace(space);
        }
    }
}

} // namespace skerry
