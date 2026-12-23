#pragma once

#include "ViewModels/FolderViewModel.h"

namespace skerry
{

enum class CommandId
{
    Back,
    Forward,
    Up,
    Refresh,
    SortByName,
    SortByModified,
    SortByType,
    SortBySize,
    SortAscending,
    SortDescending,
};

struct Shortcut
{
    winrt::Windows::System::VirtualKey key;
    winrt::Windows::System::VirtualKeyModifiers modifiers{};
    // As shown to the user.
    std::wstring text;
};

struct Command
{
    CommandId id;
    std::wstring name;
    std::optional<Shortcut> shortcut;
    std::function<bool()> canExecute;
    std::function<void()> execute;
    // Whether an option such as a sort order is active. Always false for simple actions.
    std::function<bool()> isChecked;
};

// All commands with their names and conditions. Buttons, menus and shortcuts only refer to them.
class CommandRegistry
{
public:
    explicit CommandRegistry(winrt::com_ptr<FolderViewModel> folder);

    [[nodiscard]] const std::vector<Command>& All() const noexcept;
    [[nodiscard]] const Command& Find(CommandId id) const;
    // Does nothing if the command is not available at the moment.
    void Execute(CommandId id) const;

private:
    void AddNavigation();
    void AddSorting();

    winrt::com_ptr<FolderViewModel> m_folder;
    std::vector<Command> m_commands;
};

} // namespace skerry
