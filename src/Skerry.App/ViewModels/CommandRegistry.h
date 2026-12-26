#pragma once

#include "ViewModels/FileOperationsViewModel.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderViewModel.h"
#include "ViewModels/TargetActions.h"
#include "ViewModels/ViewOptions.h"

namespace skerry
{

class FolderTabs;

enum class CommandId
{
    Back,
    BackFromFiles,
    Forward,
    Up,
    Refresh,
    SortByName,
    SortByModified,
    SortByType,
    SortBySize,
    SortAscending,
    SortDescending,
    ViewTiles,
    ViewList,
    ViewDetails,
    Enlarge,
    Shrink,
    ResetSize,
    NewFolder,
    Cut,
    Copy,
    Paste,
    Rename,
    Preview,
    Delete,
    DeletePermanently,
    InvertSelection,
    Undo,
    NewTab,
    CloseTab,
    NextTab,
    PreviousTab,
    ReopenTab,
    SplitView,
    SwitchPane,
    Open,
    ShowInFolder,
    ShowTarget,
    RunAsAdministrator,
    OpenTerminal,
    CreateLink,
    OpenInNewTab,
    OpenBeside,
    OpenWith,
    Pin,
    Unpin,
    AddToHub,
    ChangeLook,
    CopyPath,
    Properties,
    ClassicMenu,
};

struct Shortcut
{
    // None if the key is handled elsewhere.
    winrt::Windows::System::VirtualKey key;
    winrt::Windows::System::VirtualKeyModifiers modifiers{};
    // What the user sees in that case.
    std::wstring handledElsewhere;
    // Another key for the same, for example on the number pad.
    winrt::Windows::System::VirtualKey alternativeKey{winrt::Windows::System::VirtualKey::None};

    // As shown to the user.
    [[nodiscard]] std::wstring Text() const;
};

struct Command
{
    // Empty for actions that only one view offers, and for those of which there are many of the same kind.
    std::optional<CommandId> id;
    std::wstring name;
    std::optional<Shortcut> shortcut;
    std::function<bool()> canExecute;
    std::function<void()> execute;
    // Whether an option such as a sort order is active. Always false for simple actions.
    std::function<bool()> isChecked;
    // Shortcuts such as Ctrl+C and Del belong to text fields and dialogs while the user is there.
    bool isForFiles{};
    // Set by CommandRegistry. Empty for commands that never appear as a button or in a menu with icons.
    std::optional<Icon> icon;
    // Shown instead of icon, for what other programs offer.
    winrt::Microsoft::UI::Xaml::Media::ImageSource image{nullptr};

    // Does nothing if the command is not available at the moment.
    void Run() const;
};

// All commands with their names and conditions. Buttons, menus and shortcuts only refer to them.
class CommandRegistry
{
public:
    CommandRegistry(winrt::com_ptr<FolderViewModel> folder, winrt::com_ptr<FileOperationsViewModel> files,
                    ViewOptions& options, FolderTabs& tabs, TargetActions actions);

    [[nodiscard]] const std::vector<Command>& All() const noexcept;
    [[nodiscard]] const Command& Find(CommandId id) const;
    void Execute(CommandId id) const;
    // One of the commands from Open to ClassicMenu, for something other than the selection.
    [[nodiscard]] Command ForTarget(CommandId id, ActionTarget target) const;
    // Creates a file in the open folder.
    [[nodiscard]] Command ForNewFile(NewFileType type) const;
    // Opens the target with this program.
    [[nodiscard]] Command ForProgram(ProgramChoice program, ActionTarget target) const;
    // Only valid until the menu for another target is read.
    [[nodiscard]] Command ForForeignEntry(const ForeignEntry& entry) const;
    [[nodiscard]] const TargetActions& Actions() const noexcept;

private:
    void AddNavigation();
    void AddSorting();
    void AddViews();
    void AddFileOperations();
    void AddTabs(FolderTabs& tabs);
    void AddTargetActions();

    winrt::com_ptr<FolderViewModel> m_folder;
    winrt::com_ptr<FileOperationsViewModel> m_files;
    ViewOptions& m_options;
    struct TargetCommand
    {
        CommandId id;
        std::wstring name;
        std::optional<Shortcut> shortcut;
        bool (TargetActions::*canExecute)(const ActionTarget& target) const;
        void (TargetActions::*execute)(const ActionTarget& target) const;
    };

    TargetActions m_actions;
    std::vector<TargetCommand> m_targetCommands;
    std::vector<Command> m_commands;
};

} // namespace skerry
