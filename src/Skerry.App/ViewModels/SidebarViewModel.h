#pragma once

#include <winrt/Skerry.h>

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Slipway.Core/FileSystem/DriveReader.h"
#include "Shell/QuickAccessService.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderLooks.h"
#include "ViewModels/WindowParts.h"

namespace skerry
{

// The quick access of Skerry, the folders of this PC and the drives. Use it only on the UI thread.
class SidebarViewModel : public winrt::implements<SidebarViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using ItemList =
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable>;
    using ChangedHandler = winrt::delegate<>;

    SidebarViewModel(QuickAccessService& windowsQuickAccess, IconProvider& icons, FolderLooks& looks,
                     UserSettings& settings, slipway::ErrorReporter& errors);
    ~SidebarViewModel();

    // The lists report their changes themselves.
    [[nodiscard]] ItemList PinnedFolders() const;
    [[nodiscard]] ItemList ComputerFolders() const;
    [[nodiscard]] ItemList Drives() const;
    // The same drives, but they look like folders.
    [[nodiscard]] ItemList DriveFolders() const;
    // The folders of this PC without the drives. They never change.
    [[nodiscard]] winrt::Windows::Foundation::Collections::IVector<winrt::Windows::Foundation::IInspectable>
    UserFolders() const;
    // For places that are not in one of the lists.
    [[nodiscard]] winrt::Windows::Foundation::Collections::IVector<winrt::Windows::Foundation::IInspectable>
    EntriesFor(const std::vector<PinnedFolder>& folders);
    // Whether the drives are also listed after the folders of this PC, and look like them.
    void ListDrivesAsFolders(bool isWanted);

    // Looks for changed drives. At the very first start, it also takes over the folders pinned in Windows.
    void Refresh();

    void MovePinnedFolder(uint32_t from, uint32_t to);
    void SavePinnedFolders();
    void PinFolder(const std::wstring& path);
    // Skips folders that are already there.
    void PinFolders(const std::vector<PinnedFolder>& folders);
    void UnpinFolder(const std::wstring& path);
    [[nodiscard]] bool IsPinned(const std::wstring& path) const;
    void ShowCurrentFolder(const std::wstring& path);

    // Folders that are pinned in Windows, but not in Skerry. found runs later, and not at all if that fails.
    void FindImportableFolders(std::function<void(ItemList folders)> found);

    // Of the quick access, "This PC" or the drives. Empty: drives with their usage.
    [[nodiscard]] std::optional<SidebarLayout> LayoutOf(WindowPart section) const;
    void Arrange(WindowPart section, std::optional<SidebarLayout> layout);
    winrt::event_token LayoutChanged(ChangedHandler const& handler);
    void LayoutChanged(winrt::event_token const& token) noexcept;

private:
    void ReadFromWindows(std::function<void(const std::vector<PinnedFolder>&)> completed);
    [[nodiscard]] winrt::Windows::Foundation::IInspectable CreateEntry(const PinnedFolder& folder);
    void ShowLooks();

    void RefreshDrives();
    void UpdateDriveFolders();
    // Lets the entries after the first ones show the drives.
    static void FollowDrives(const ItemList& folders, uint32_t first,
                             const std::vector<winrt::Skerry::DriveViewModel>& drives);
    static winrt::fire_and_forget ReadSpaceInBackground(
        winrt::weak_ref<SidebarViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, slipway::Drive drive);
    void ShowSpace(const slipway::Drive& drive, const slipway::Result<slipway::DriveSpace>& space);

    QuickAccessService& m_windowsQuickAccess;
    IconProvider& m_icons;
    FolderLooks& m_looks;
    winrt::event_token m_looksChanged;
    UserSettings& m_settings;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    ItemList m_pinnedFolders;
    ItemList m_computerFolders;
    // Without the drives that may follow.
    uint32_t m_computerFolderCount{};
    bool m_listsDrivesAsFolders{};
    ItemList m_drives;
    ItemList m_driveFolders;
    std::vector<slipway::Drive> m_shownDrives;
    bool m_isDriveErrorReported{};
    std::wstring m_currentPath;
    bool m_isTakingOver{};
    winrt::event<ChangedHandler> m_layoutChanged;
    // An unreachable drive can take many seconds. It must not be asked again in the meantime.
    std::vector<slipway::Drive> m_drivesBeingRead;
};

} // namespace skerry
