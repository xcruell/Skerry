#pragma once

#include "ViewModels/FileOperationsViewModel.h"
#include "Slipway/Commands/CustomShortcuts.h"
#include "Themes/Icons.h"
#include "ViewModels/FolderViewModel.h"
#include "ViewModels/TargetActions.h"
#include "ViewModels/ViewOptions.h"

namespace skerry
{

class FolderTabs;

namespace CommandId
{

inline constexpr slipway::CommandName Back{L"back"};
inline constexpr slipway::CommandName BackFromFiles{L"backFromFiles"};
inline constexpr slipway::CommandName Forward{L"forward"};
inline constexpr slipway::CommandName Up{L"up"};
inline constexpr slipway::CommandName Refresh{L"refresh"};
inline constexpr slipway::CommandName SortByName{L"sortByName"};
inline constexpr slipway::CommandName SortByModified{L"sortByModified"};
inline constexpr slipway::CommandName SortByType{L"sortByType"};
inline constexpr slipway::CommandName SortBySize{L"sortBySize"};
inline constexpr slipway::CommandName SortAscending{L"sortAscending"};
inline constexpr slipway::CommandName SortDescending{L"sortDescending"};
inline constexpr slipway::CommandName ViewTiles{L"viewTiles"};
inline constexpr slipway::CommandName ViewList{L"viewList"};
inline constexpr slipway::CommandName ViewDetails{L"viewDetails"};
inline constexpr slipway::CommandName ShowHiddenFiles{L"showHiddenFiles"};
inline constexpr slipway::CommandName Enlarge{L"enlarge"};
inline constexpr slipway::CommandName Shrink{L"shrink"};
inline constexpr slipway::CommandName ResetSize{L"resetSize"};
inline constexpr slipway::CommandName NewFolder{L"newFolder"};
inline constexpr slipway::CommandName Cut{L"cut"};
inline constexpr slipway::CommandName Copy{L"copy"};
inline constexpr slipway::CommandName Paste{L"paste"};
inline constexpr slipway::CommandName Rename{L"rename"};
inline constexpr slipway::CommandName BulkRename{L"bulkRename"};
inline constexpr slipway::CommandName PackAsZip{L"packAsZip"};
inline constexpr slipway::CommandName Unpack{L"unpack"};
inline constexpr slipway::CommandName Preview{L"preview"};
inline constexpr slipway::CommandName Delete{L"delete"};
inline constexpr slipway::CommandName DeletePermanently{L"deletePermanently"};
inline constexpr slipway::CommandName InvertSelection{L"invertSelection"};
inline constexpr slipway::CommandName Undo{L"undo"};
inline constexpr slipway::CommandName NewTab{L"newTab"};
inline constexpr slipway::CommandName CloseTab{L"closeTab"};
inline constexpr slipway::CommandName NextTab{L"nextTab"};
inline constexpr slipway::CommandName PreviousTab{L"previousTab"};
inline constexpr slipway::CommandName ReopenTab{L"reopenTab"};
inline constexpr slipway::CommandName SplitView{L"splitView"};
inline constexpr slipway::CommandName SwitchPane{L"switchPane"};
inline constexpr slipway::CommandName Open{L"open"};
inline constexpr slipway::CommandName ShowInFolder{L"showInFolder"};
inline constexpr slipway::CommandName ShowTarget{L"showTarget"};
inline constexpr slipway::CommandName RunAsAdministrator{L"runAsAdministrator"};
inline constexpr slipway::CommandName OpenInCalloo{L"openInCalloo"};
inline constexpr slipway::CommandName OpenInMirrie{L"openInMirrie"};
inline constexpr slipway::CommandName EditInTystie{L"editInTystie"};
inline constexpr slipway::CommandName OpenTerminal{L"openTerminal"};
inline constexpr slipway::CommandName OpenRecycleBin{L"openRecycleBin"};
inline constexpr slipway::CommandName Eject{L"eject"};
inline constexpr slipway::CommandName DisconnectDrive{L"disconnectDrive"};
inline constexpr slipway::CommandName ConnectNetworkDrive{L"connectNetworkDrive"};
inline constexpr slipway::CommandName ThisPc{L"thisPc"};
inline constexpr slipway::CommandName StorageUse{L"storageUse"};
inline constexpr slipway::CommandName FindDuplicates{L"findDuplicates"};
inline constexpr slipway::CommandName CompareFolders{L"compareFolders"};
inline constexpr slipway::CommandName CreateLink{L"createLink"};
inline constexpr slipway::CommandName OpenInNewTab{L"openInNewTab"};
inline constexpr slipway::CommandName OpenInNewWindow{L"openInNewWindow"};
inline constexpr slipway::CommandName OpenBeside{L"openBeside"};
inline constexpr slipway::CommandName OpenWith{L"openWith"};
inline constexpr slipway::CommandName Pin{L"pin"};
inline constexpr slipway::CommandName Unpin{L"unpin"};
inline constexpr slipway::CommandName AddToHub{L"addToHub"};
inline constexpr slipway::CommandName ChangeLook{L"changeLook"};
inline constexpr slipway::CommandName CopyPath{L"copyPath"};
inline constexpr slipway::CommandName Properties{L"properties"};
inline constexpr slipway::CommandName ClassicMenu{L"classicMenu"};
// These belong to the window.
inline constexpr slipway::CommandName Hub{L"hub"};
inline constexpr slipway::CommandName Settings{L"settings"};
inline constexpr slipway::CommandName SearchCommands{L"searchCommands"};

} // namespace CommandId

// All commands with their names and conditions. Buttons, menus and shortcuts only refer to them.
class CommandRegistry
{
public:
    CommandRegistry(winrt::com_ptr<FolderViewModel> folder, winrt::com_ptr<FileOperationsViewModel> files,
                    ViewOptions& options, FolderTabs& tabs, TargetActions actions,
                    slipway::CustomShortcuts& shortcuts);
    ~CommandRegistry();
    CommandRegistry(const CommandRegistry&) = delete;
    CommandRegistry& operator=(const CommandRegistry&) = delete;

    [[nodiscard]] const std::vector<slipway::Command>& All() const noexcept;
    [[nodiscard]] const slipway::Command& Find(slipway::CommandName id) const;
    void Execute(slipway::CommandName id) const;
    // One of the commands from Open to ClassicMenu, for something other than the selection.
    [[nodiscard]] slipway::Command ForTarget(slipway::CommandName id, ActionTarget target) const;
    // Creates a file in the open folder.
    [[nodiscard]] slipway::Command ForNewFile(slipway::NewFileType type) const;
    // Opens the target with this program.
    [[nodiscard]] slipway::Command ForProgram(ProgramChoice program, ActionTarget target) const;
    [[nodiscard]] slipway::Command ForTerminal(Terminal terminal, bool asAdministrator,
                                               ActionTarget target) const;
    // Where users often want to go: the desktop, the drives, the recycle bin and so on. Each list is a
    // group of its own.
    [[nodiscard]] std::vector<std::vector<slipway::Command>> ForPlaces() const;
    // Only valid until the menu for another target is read.
    [[nodiscard]] slipway::Command ForForeignEntry(const ForeignEntry& entry) const;
    [[nodiscard]] const TargetActions& Actions() const noexcept;

private:
    void AddNavigation();
    void AddSorting();
    void AddViews();
    void AddFileOperations();
    void AddTabs(FolderTabs& tabs);
    void AddTargetActions();
    void ApplyShortcuts();

    winrt::com_ptr<FolderViewModel> m_folder;
    winrt::com_ptr<FileOperationsViewModel> m_files;
    ViewOptions& m_options;
    struct TargetCommand
    {
        slipway::CommandName id;
        std::wstring name;
        std::optional<slipway::Shortcut> shortcut;
        bool (TargetActions::*canExecute)(const ActionTarget& target) const;
        void (TargetActions::*execute)(const ActionTarget& target) const;
    };

    TargetActions m_actions;
    std::vector<TargetCommand> m_targetCommands;
    std::vector<slipway::Command> m_commands;
    slipway::CustomShortcuts& m_shortcuts;
    winrt::event_token m_shortcutsChanged;
};

} // namespace skerry
