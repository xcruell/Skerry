#pragma once

#include <winrt/Skerry.h>

#include "Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "FileSystem/DriveReader.h"
#include "Shell/QuickAccessService.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// The quick access of Skerry, the folders of this PC and the drives. Use it only on the UI thread.
class SidebarViewModel : public winrt::implements<SidebarViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using ItemList =
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable>;
    using ChangedHandler = winrt::delegate<>;

    SidebarViewModel(QuickAccessService& windowsQuickAccess, IconProvider& icons, UserSettings& settings,
                     ErrorReporter& errors);

    // The lists report their changes themselves.
    [[nodiscard]] ItemList PinnedFolders() const;
    [[nodiscard]] ItemList ComputerFolders() const;
    [[nodiscard]] ItemList Drives() const;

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

    // section is an id that the view chooses.
    [[nodiscard]] bool IsExpanded(const std::wstring& section) const;
    void IsExpanded(const std::wstring& section, bool isExpanded);

    [[nodiscard]] QuickAccessLayout Layout() const noexcept;
    void Layout(QuickAccessLayout layout);
    winrt::event_token LayoutChanged(ChangedHandler const& handler);
    void LayoutChanged(winrt::event_token const& token) noexcept;

private:
    void ReadFromWindows(std::function<void(const std::vector<PinnedFolder>&)> completed);
    [[nodiscard]] winrt::Windows::Foundation::IInspectable CreateEntry(const PinnedFolder& folder);
    [[nodiscard]] IconProvider::ImageSource IconFor(const PinnedFolder& folder);

    void RefreshDrives();
    static winrt::fire_and_forget ReadSpaceInBackground(
        winrt::weak_ref<SidebarViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, Drive drive);
    void ShowSpace(const Drive& drive, const Result<DriveSpace>& space);

    QuickAccessService& m_windowsQuickAccess;
    IconProvider& m_icons;
    UserSettings& m_settings;
    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    ItemList m_pinnedFolders;
    ItemList m_computerFolders;
    ItemList m_drives;
    std::vector<Drive> m_shownDrives;
    std::wstring m_currentPath;
    bool m_isTakingOver{};
    winrt::event<ChangedHandler> m_layoutChanged;
    // An unreachable drive can take many seconds. It must not be asked again in the meantime.
    std::vector<Drive> m_drivesBeingRead;
};

} // namespace skerry
