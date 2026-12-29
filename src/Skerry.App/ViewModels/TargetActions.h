#pragma once

#include <winrt/Windows.Graphics.h>

#include "Shell/DriveConnections.h"
#include "Shell/ForeignMenu.h"
#include "Shell/ShellContextMenu.h"
#include "Shell/SiblingPrograms.h"
#include "ViewModels/EntryProperties.h"
#include "ViewModels/FolderViewModel.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/PageRequests.h"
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
    // All of several paths are folders.
    bool areFolders{};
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
                  EntryProperties& properties, FileLauncher& launcher, DriveConnections& connections,
                  ShellContextMenu& classicMenu, ForeignMenu& foreignMenu,
                  std::shared_ptr<const PageRequests> pages);

    [[nodiscard]] bool CanOpen(const ActionTarget& target) const;
    [[nodiscard]] bool CanShowInFolder(const ActionTarget& target) const;
    [[nodiscard]] bool IsLink(const ActionTarget& target) const;
    [[nodiscard]] bool IsProgram(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenTerminal(const ActionTarget& target) const;
    [[nodiscard]] bool CanMeasure(const ActionTarget& target) const;
    // Two folders, or the two halves of a split view.
    [[nodiscard]] bool CanCompare(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenInNewTab(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenWith(const ActionTarget& target) const;
    // Only if the program is there.
    [[nodiscard]] bool CanOpenInCalloo(const ActionTarget& target) const;
    [[nodiscard]] bool CanOpenInMirrie(const ActionTarget& target) const;
    [[nodiscard]] bool CanEditInTystie(const ActionTarget& target) const;
    [[nodiscard]] bool CanEject(const ActionTarget& target) const;
    [[nodiscard]] bool CanDisconnect(const ActionTarget& target) const;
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
    void OpenInMirrie(const ActionTarget& target) const;
    void EditInTystie(const ActionTarget& target) const;
    // Windows Terminal, or PowerShell where it is not installed.
    void OpenTerminal(const ActionTarget& target) const;
    void OpenThisTerminal(const ActionTarget& target, Terminal terminal, bool asAdministrator) const;
    // For all drives together.
    void OpenRecycleBin() const;
    void ShowThisPc() const;
    // Both leave the drive first.
    void Eject(const ActionTarget& target) const;
    void Disconnect(const ActionTarget& target) const;
    void ConnectNetworkDrive() const;
    // Shows what takes up the space in a folder or drive.
    void Measure(const ActionTarget& target) const;
    void FindDuplicates(const ActionTarget& target) const;
    void Compare(const ActionTarget& target) const;

    struct Place
    {
        std::wstring name;
        std::wstring path;
        winrt::Microsoft::UI::Xaml::Media::ImageSource icon;
    };
    // The folders of the user, and the drives.
    [[nodiscard]] std::vector<Place> UserFolders() const;
    [[nodiscard]] std::vector<Place> Drives() const;
    void OpenInNewTab(const ActionTarget& target) const;
    void OpenInNewWindow(const ActionTarget& target) const;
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
    // Runs action with the parsed folders, or tells the user why one of them is none.
    void WithFolders(
        const std::vector<std::wstring>& paths,
        const std::function<void(const std::vector<slipway::FolderPath>& folders)>& action) const;
    [[nodiscard]] bool CanOpenIn(const SiblingProgram& program, const ActionTarget& target) const;
    void OpenIn(const SiblingProgram& program, const ActionTarget& target) const;

    winrt::com_ptr<FolderViewModel> m_folder;
    winrt::com_ptr<SidebarViewModel> m_sidebar;
    FolderTabs& m_tabs;
    FolderLooks& m_looks;
    winrt::com_ptr<HubViewModel> m_hub;
    EntryProperties& m_properties;
    FileLauncher& m_launcher;
    DriveConnections& m_connections;
    ShellContextMenu& m_classicMenu;
    ForeignMenu& m_foreignMenu;
    std::shared_ptr<const PageRequests> m_pages;
};

} // namespace skerry
