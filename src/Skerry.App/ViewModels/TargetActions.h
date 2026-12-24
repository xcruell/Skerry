#pragma once

#include <winrt/Windows.Graphics.h>

#include "Shell/ShellContextMenu.h"
#include "ViewModels/FolderViewModel.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/SidebarViewModel.h"

namespace skerry
{

class FolderTabs;

// What a command refers to: selected entries, a tile of the sidebar, or the open folder.
struct ActionTarget
{
    std::vector<std::wstring> paths;
    // There is exactly one path, and it is a folder.
    bool isFolder{};
    // The empty area inside of the open folder.
    bool isBackground{};
    // In pixels of the screen. Only while a menu is open.
    std::optional<winrt::Windows::Graphics::PointInt32> menuPosition;
};

// Actions that do not change files. Use it only on the UI thread.
class TargetActions
{
public:
    TargetActions(winrt::com_ptr<FolderViewModel> folder, winrt::com_ptr<SidebarViewModel> sidebar,
                  FolderTabs& tabs, FolderLooks& looks, winrt::com_ptr<HubViewModel> hub,
                  FileLauncher& launcher, ShellContextMenu& classicMenu);

    [[nodiscard]] bool CanOpen(const ActionTarget& target) const;
    [[nodiscard]] bool CanShowInFolder(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenInNewTab(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenWith(const ActionTarget& target) const;
    [[nodiscard]] bool CanPin(const ActionTarget& target) const;
    [[nodiscard]] bool CanUnpin(const ActionTarget& target) const;
    [[nodiscard]] bool CanAddToHub(const ActionTarget& target) const;
    [[nodiscard]] bool CanChangeLook(const ActionTarget& target) const;
    [[nodiscard]] bool CanShowClassicMenu(const ActionTarget& target) const;
    // Windows can show properties and its own menu only for entries of one folder.
    [[nodiscard]] bool HasOneFolder(const ActionTarget& target) const;
    [[nodiscard]] bool HasPaths(const ActionTarget& target) const;

    void Open(const ActionTarget& target) const;
    void ShowInFolder(const ActionTarget& target) const;
    void OpenInNewTab(const ActionTarget& target) const;
    void OpenBeside(const ActionTarget& target) const;
    void OpenWith(const ActionTarget& target) const;
    void Pin(const ActionTarget& target) const;
    void Unpin(const ActionTarget& target) const;
    void AddToHub(const ActionTarget& target) const;
    void ChangeLook(const ActionTarget& target) const;
    void CopyPath(const ActionTarget& target) const;
    void ShowProperties(const ActionTarget& target) const;
    void ShowClassicMenu(const ActionTarget& target) const;

private:
    winrt::com_ptr<FolderViewModel> m_folder;
    winrt::com_ptr<SidebarViewModel> m_sidebar;
    FolderTabs& m_tabs;
    FolderLooks& m_looks;
    winrt::com_ptr<HubViewModel> m_hub;
    FileLauncher& m_launcher;
    ShellContextMenu& m_classicMenu;
};

} // namespace skerry
