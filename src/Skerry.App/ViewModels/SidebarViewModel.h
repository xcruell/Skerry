#pragma once

#include <winrt/Skerry.h>

#include "Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "FileSystem/DriveReader.h"
#include "Shell/QuickAccessService.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// Pinned folders and drives. Use it only on the UI thread.
class SidebarViewModel : public winrt::implements<SidebarViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using ItemList =
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable>;

    SidebarViewModel(QuickAccessService& quickAccess, IconProvider& icons, UserSettings& settings,
                     ErrorReporter& errors);

    // Both lists report their changes themselves.
    [[nodiscard]] ItemList PinnedFolders() const;
    [[nodiscard]] ItemList Drives() const;

    // Looks for changes. Does nothing for parts that are still being read.
    void Refresh();
    // Changes the order in Skerry. The quick access of Windows keeps its own.
    void MovePinnedFolder(uint32_t from, uint32_t to);
    void SavePinnedFolderOrder();
    // Also changes the quick access of Windows.
    void PinFolder(std::wstring path);
    void UnpinFolder(std::wstring path);
    [[nodiscard]] bool IsPinned(const std::wstring& path) const;
    // Highlights the pinned folder that is open.
    void ShowCurrentFolder(const std::wstring& path);

private:
    using PinnedFoldersResult = Result<std::vector<PinnedFolder>>;

    void RefreshPinnedFolders();
    [[nodiscard]] QuickAccessService::ChangeCompletion RefreshAfterChange();
    void ShowPinnedFolders(const PinnedFoldersResult& result);
    [[nodiscard]] IconProvider::ImageSource IconFor(const PinnedFolder& folder);

    void RefreshDrives();
    static winrt::fire_and_forget ReadSpaceInBackground(
        winrt::weak_ref<SidebarViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, Drive drive);
    void ShowSpace(const Drive& drive, const Result<DriveSpace>& space);

    QuickAccessService& m_quickAccess;
    IconProvider& m_icons;
    UserSettings& m_settings;
    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    ItemList m_pinnedFolders;
    ItemList m_drives;
    std::vector<PinnedFolder> m_shownFolders;
    std::vector<Drive> m_shownDrives;
    std::wstring m_currentPath;
    bool m_isReadingFolders{};
    // An unreachable drive can take many seconds. It must not be asked again in the meantime.
    std::vector<Drive> m_drivesBeingRead;
};

} // namespace skerry
