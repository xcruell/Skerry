#include "pch.h"
#include "ViewModels/SidebarViewModel.h"

#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Files/SpecialFolders.h"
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

constexpr const wchar_t* ErrorContext = L"Sidebar";

winrt::com_ptr<FolderImplementation> ImplementationOf(const IInspectable& entry)
{
    return winrt::get_self<FolderImplementation>(entry.as<winrt::Skerry::PinnedFolderViewModel>())
        ->get_strong();
}

const PinnedFolder& FolderOf(const IInspectable& entry)
{
    // The list keeps the entry.
    return ImplementationOf(entry)->Folder();
}

} // namespace

SidebarViewModel::SidebarViewModel(QuickAccessService& windowsQuickAccess, IconProvider& icons,
                                   FolderLooks& looks, UserSettings& settings, slipway::ErrorReporter& errors)
    : m_windowsQuickAccess{windowsQuickAccess}, m_icons{icons}, m_looks{looks}, m_settings{settings},
      m_errors{errors}, m_dispatcher{DispatcherQueue::GetForCurrentThread()},
      m_pinnedFolders{winrt::single_threaded_observable_vector<IInspectable>()},
      m_computerFolders{winrt::single_threaded_observable_vector<IInspectable>()},
      m_drives{winrt::single_threaded_observable_vector<IInspectable>()},
      m_driveFolders{winrt::single_threaded_observable_vector<IInspectable>()}
{
    if (const auto& folders = m_settings.Current().pinnedFolders)
    {
        for (const PinnedFolder& folder : *folders)
        {
            m_pinnedFolders.Append(CreateEntry(folder));
        }
    }
    for (const auto& [folder, path] : slipway::ComputerFolders())
    {
        m_computerFolders.Append(CreateEntry({slipway::NameOf(folder), path.wstring()}));
    }
    m_computerFolderCount = m_computerFolders.Size();
    m_looksChanged = m_looks.Changed([this] { m_errors.Guard(ErrorContext, [&] { ShowLooks(); }); });
}

SidebarViewModel::~SidebarViewModel()
{
    m_looks.Changed(m_looksChanged);
}

void SidebarViewModel::ShowLooks()
{
    const auto show = [&](const ItemList& folders, uint32_t count) {
        for (uint32_t index = 0; index < count; ++index)
        {
            const auto folder = ImplementationOf(folders.GetAt(index));
            folder->Icon(m_looks.IconOf(folder->Folder().path));
        }
    };
    show(m_pinnedFolders, m_pinnedFolders.Size());
    show(m_computerFolders, m_computerFolderCount);
}

SidebarViewModel::ItemList SidebarViewModel::PinnedFolders() const
{
    return m_pinnedFolders;
}

SidebarViewModel::ItemList SidebarViewModel::ComputerFolders() const
{
    return m_computerFolders;
}

SidebarViewModel::ItemList SidebarViewModel::DriveFolders() const
{
    return m_driveFolders;
}

winrt::Windows::Foundation::Collections::IVector<IInspectable> SidebarViewModel::UserFolders() const
{
    const auto folders = winrt::single_threaded_vector<IInspectable>();
    for (uint32_t index = 0; index < m_computerFolderCount; ++index)
    {
        folders.Append(m_computerFolders.GetAt(index));
    }
    return folders;
}

winrt::Windows::Foundation::Collections::IVector<IInspectable> SidebarViewModel::EntriesFor(
    const std::vector<PinnedFolder>& folders)
{
    const auto entries = winrt::single_threaded_vector<IInspectable>();
    for (const PinnedFolder& folder : folders)
    {
        entries.Append(CreateEntry(folder));
    }
    return entries;
}

SidebarViewModel::ItemList SidebarViewModel::Drives() const
{
    return m_drives;
}

void SidebarViewModel::Refresh()
{
    if (!m_settings.Current().pinnedFolders && !std::exchange(m_isTakingOver, true))
    {
        ReadFromWindows([this](const std::vector<PinnedFolder>& folders) { PinFolders(folders); });
    }
    RefreshDrives();
}

void SidebarViewModel::MovePinnedFolder(uint32_t from, uint32_t to)
{
    const auto entry = m_pinnedFolders.GetAt(from);
    m_pinnedFolders.RemoveAt(from);
    m_pinnedFolders.InsertAt(to, entry);
}

void SidebarViewModel::SavePinnedFolders()
{
    std::vector<PinnedFolder> folders;
    std::ranges::transform(m_pinnedFolders, std::back_inserter(folders), FolderOf);
    m_settings.Change([&folders](Settings& settings) { settings.pinnedFolders = std::move(folders); });
}

void SidebarViewModel::PinFolder(const std::wstring& path)
{
    PinFolders({{slipway::FolderPath::Parse(path).Value().Name(), path}});
}

void SidebarViewModel::PinFolders(const std::vector<PinnedFolder>& folders)
{
    for (const PinnedFolder& folder : folders)
    {
        if (!IsPinned(folder.path))
        {
            m_pinnedFolders.Append(CreateEntry(folder));
        }
    }
    SavePinnedFolders();
    ShowCurrentFolder(m_currentPath);
}

void SidebarViewModel::UnpinFolder(const std::wstring& path)
{
    for (uint32_t index = m_pinnedFolders.Size(); index-- > 0;)
    {
        if (slipway::IsSamePath(FolderOf(m_pinnedFolders.GetAt(index)).path, path))
        {
            m_pinnedFolders.RemoveAt(index);
        }
    }
    SavePinnedFolders();
}

bool SidebarViewModel::IsPinned(const std::wstring& path) const
{
    return std::ranges::any_of(m_pinnedFolders, [&](const IInspectable& entry) {
        return slipway::IsSamePath(FolderOf(entry).path, path);
    });
}

void SidebarViewModel::FindImportableFolders(std::function<void(ItemList folders)> found)
{
    ReadFromWindows([this, found = std::move(found)](const std::vector<PinnedFolder>& folders) {
        const auto importable = winrt::single_threaded_observable_vector<IInspectable>();
        for (const PinnedFolder& folder : folders)
        {
            if (!IsPinned(folder.path))
            {
                importable.Append(CreateEntry(folder));
            }
        }
        found(importable);
    });
}

void SidebarViewModel::ReadFromWindows(std::function<void(const std::vector<PinnedFolder>&)> completed)
{
    m_windowsQuickAccess.ReadPinnedFolders(
        [weakSelf = get_weak(), dispatcher = m_dispatcher,
         completed = std::move(completed)](slipway::Result<std::vector<PinnedFolder>> result) {
            slipway::PostToUiThread(dispatcher, [weakSelf, completed, result = std::move(result)] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] {
                        if (!result.HasValue())
                        {
                            self->m_errors.Report(ErrorContext, result.Error().Message());
                            return;
                        }
                        completed(result.Value());
                    });
                }
            });
        });
}

std::optional<SidebarLayout> SidebarViewModel::LayoutOf(WindowPart section) const
{
    const Settings& settings = m_settings.Current();
    switch (section)
    {
    case WindowPart::QuickAccess:
        return settings.quickAccessLayout;
    case WindowPart::ThisPc:
        return settings.computerLayout.value_or(settings.quickAccessLayout);
    case WindowPart::Drives:
        return settings.driveLayout;
    default:
        FAIL_FAST();
    }
}

void SidebarViewModel::Arrange(WindowPart section, std::optional<SidebarLayout> layout)
{
    m_settings.Change([&](Settings& settings) {
        if (section == WindowPart::Drives)
        {
            settings.driveLayout = layout;
            return;
        }
        // From now on, both are independent.
        settings.computerLayout = settings.computerLayout.value_or(settings.quickAccessLayout);
        (section == WindowPart::ThisPc ? *settings.computerLayout : settings.quickAccessLayout) =
            layout.value();
    });
    m_layoutChanged();
}

winrt::event_token SidebarViewModel::LayoutChanged(ChangedHandler const& handler)
{
    return m_layoutChanged.add(handler);
}

void SidebarViewModel::LayoutChanged(winrt::event_token const& token) noexcept
{
    m_layoutChanged.remove(token);
}

void SidebarViewModel::ShowCurrentFolder(const std::wstring& path)
{
    m_currentPath = path;
    for (const ItemList& folders : {m_pinnedFolders, m_computerFolders, m_driveFolders})
    {
        for (const auto& entry : folders)
        {
            const auto folder = ImplementationOf(entry);
            folder->IsCurrent(slipway::IsSamePath(folder->Path(), path));
        }
    }
}

IInspectable SidebarViewModel::CreateEntry(const PinnedFolder& folder)
{
    return winrt::make<FolderImplementation>(folder, m_looks.IconOf(folder.path));
}

void SidebarViewModel::RefreshDrives()
{
    auto [drives, error] = slipway::ListDrives(m_settings.Current().showsNetworkDrives);
    // This runs whenever the window comes to the front. One message is enough.
    if (error && !std::exchange(m_isDriveErrorReported, true))
    {
        m_errors.Report(ErrorContext, std::format(L"{}\n{}", error->path, error->Message()));
    }
    if (drives != m_shownDrives)
    {
        m_shownDrives = std::move(drives);
        m_drives.Clear();
        for (const slipway::Drive& drive : m_shownDrives)
        {
            const slipway::IconName icon =
                drive.kind == slipway::DriveKind::Network ? Icon::NetworkDrive : Icon::LocalDrive;
            m_drives.Append(winrt::make<DriveImplementation>(drive, m_icons.Get(icon)));
        }
        UpdateDriveFolders();
    }
    for (const slipway::Drive& drive : m_shownDrives)
    {
        if (std::ranges::find(m_drivesBeingRead, drive) == m_drivesBeingRead.end())
        {
            m_drivesBeingRead.push_back(drive);
            ReadSpaceInBackground(get_weak(), m_dispatcher, drive);
        }
    }
}

winrt::fire_and_forget SidebarViewModel::ReadSpaceInBackground(winrt::weak_ref<SidebarViewModel> weakSelf,
                                                               DispatcherQueue dispatcher,
                                                               slipway::Drive drive)
{
    co_await winrt::resume_background();

    std::optional<slipway::Result<slipway::DriveSpace>> space;
    std::exception_ptr unexpectedError;
    try
    {
        space = slipway::ReadDriveSpace(drive);
    }
    catch (...)
    {
        unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [weakSelf, drive, space, unexpectedError] {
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
    });
}

void SidebarViewModel::ShowSpace(const slipway::Drive& drive,
                                 const slipway::Result<slipway::DriveSpace>& space)
{
    for (const auto& entry : m_drives)
    {
        const auto shown = winrt::get_self<DriveImplementation>(entry.as<winrt::Skerry::DriveViewModel>());
        if (shown->Drive() == drive)
        {
            shown->ShowSpace(space);
        }
    }
    // The name of a drive is only known now.
    UpdateDriveFolders();
}

void SidebarViewModel::ListDrivesAsFolders(bool isWanted)
{
    m_listsDrivesAsFolders = isWanted;
    UpdateDriveFolders();
}

void SidebarViewModel::UpdateDriveFolders()
{
    std::vector<winrt::Skerry::DriveViewModel> drives;
    std::ranges::transform(m_drives, std::back_inserter(drives), [](const IInspectable& entry) {
        return entry.as<winrt::Skerry::DriveViewModel>();
    });
    FollowDrives(m_driveFolders, 0, drives);
    if (!m_listsDrivesAsFolders)
    {
        drives.clear();
    }
    FollowDrives(m_computerFolders, m_computerFolderCount, drives);
    ShowCurrentFolder(m_currentPath);
}

void SidebarViewModel::FollowDrives(const ItemList& folders, uint32_t first,
                                    const std::vector<winrt::Skerry::DriveViewModel>& drives)
{
    // Entries that stay are not replaced, so that they keep the focus.
    bool isSame = folders.Size() == first + drives.size();
    for (uint32_t index = 0; isSame && index < drives.size(); ++index)
    {
        isSame = FolderOf(folders.GetAt(first + index)).path == drives[index].Path();
    }
    while (!isSame && folders.Size() > first)
    {
        folders.RemoveAtEnd();
    }
    for (uint32_t index = 0; index < drives.size(); ++index)
    {
        std::wstring name = winrt::get_self<DriveImplementation>(drives[index])->ShortName();
        if (isSame)
        {
            ImplementationOf(folders.GetAt(first + index))->Name(std::move(name));
        }
        else
        {
            folders.Append(winrt::make<FolderImplementation>(
                PinnedFolder{std::move(name), std::wstring{drives[index].Path()}}, drives[index].Icon()));
        }
    }
}

} // namespace skerry
