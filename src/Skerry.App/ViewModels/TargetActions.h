#pragma once

#include <winrt/Windows.Graphics.h>

#include "Shell/ForeignMenu.h"
#include "Shell/ShellContextMenu.h"
#include "Shell/SiblingPrograms.h"
#include "ViewModels/EntryProperties.h"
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
                  EntryProperties& properties, FileLauncher& launcher, ShellContextMenu& classicMenu,
                  ForeignMenu& foreignMenu);

    [[nodiscard]] bool CanOpen(const ActionTarget& target) const;
    [[nodiscard]] bool CanShowInFolder(const ActionTarget& target) const;
    [[nodiscard]] bool IsLink(const ActionTarget& target) const;
    [[nodiscard]] bool IsProgram(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenTerminal(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenInNewTab(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenWith(const ActionTarget& target) const;
    // Only if the program is there.
    [[nodiscard]] bool CanOpenInCalloo(const ActionTarget& target) const;
    [[nodiscard]] bool CanEditInTystie(const ActionTarget& target) const;
    [[nodiscard]] bool CanPin(const ActionTarget& target) const;
    [[nodiscard]] bool CanUnpin(const ActionTarget& target) const;
    [[nodiscard]] bool CanAddToHub(const ActionTarget& target) const;
    [[nodiscard]] bool CanChangeLook(const ActionTarget& target) const;
    [[nodiscard]] bool CanShowClassicMenu(const ActionTarget& target) const;
    [[nodiscard]] bool CanShowProperties(const ActionTarget& target) const;
    // Windows can show its own properties and menu only for entries of one folder.
    [[nodiscard]] bool HasOneFolder(const ActionTarget& target) const;
    [[nodiscard]] bool HasPaths(const ActionTarget& target) const;

    void Open(const ActionTarget& target) const;
    void ShowInFolder(const ActionTarget& target) const;
    // Shows the file that a shortcut leads to, in its folder.
    void ShowTarget(const ActionTarget& target) const;
    void RunAsAdministrator(const ActionTarget& target) const;
    void OpenInCalloo(const ActionTarget& target) const;
    void EditInTystie(const ActionTarget& target) const;
    void OpenTerminal(const ActionTarget& target) const;
    void OpenInNewTab(const ActionTarget& target) const;
    void OpenBeside(const ActionTarget& target) const;
    void OpenWith(const ActionTarget& target) const;
    void OpenWithProgram(const ActionTarget& target, const std::wstring& programId) const;
    // Both run found on another thread.
    void FindPrograms(const ActionTarget& target, int iconSize,
                      std::function<void(std::vector<ProgramChoice>)> found) const;
    void FindForeignEntries(const ActionTarget& target,
                            std::function<void(std::vector<ForeignEntry>)> found) const;
    // One of those that were found last.
    void RunForeignEntry(uint32_t command) const;
    void Pin(const ActionTarget& target) const;
    void Unpin(const ActionTarget& target) const;
    void AddToHub(const ActionTarget& target) const;
    void ChangeLook(const ActionTarget& target) const;
    void CopyPath(const ActionTarget& target) const;
    void ShowProperties(const ActionTarget& target) const;
    void ShowClassicMenu(const ActionTarget& target) const;

private:
    [[nodiscard]] bool CanOpenIn(const SiblingProgram& program, const ActionTarget& target) const;
    void OpenIn(const SiblingProgram& program, const ActionTarget& target) const;

    winrt::com_ptr<FolderViewModel> m_folder;
    winrt::com_ptr<SidebarViewModel> m_sidebar;
    FolderTabs& m_tabs;
    FolderLooks& m_looks;
    winrt::com_ptr<HubViewModel> m_hub;
    EntryProperties& m_properties;
    FileLauncher& m_launcher;
    ShellContextMenu& m_classicMenu;
    ForeignMenu& m_foreignMenu;
};

} // namespace skerry
