#include "pch.h"
#include "ViewModels/CommandRegistry.h"

#include "ViewModels/FolderTabs.h"

namespace skerry
{

using winrt::Windows::System::VirtualKey;
using winrt::Windows::System::VirtualKeyModifiers;

namespace
{

bool Always()
{
    return true;
}

bool Never()
{
    return false;
}

std::optional<Icon> IconOf(CommandId id)
{
    switch (id)
    {
    case CommandId::Back:
        return Icon::Back;
    case CommandId::Forward:
        return Icon::Forward;
    case CommandId::Up:
        return Icon::Up;
    case CommandId::Refresh:
        return Icon::Refresh;
    case CommandId::NewFolder:
        return Icon::NewFolder;
    case CommandId::Cut:
        return Icon::Cut;
    case CommandId::Copy:
        return Icon::Copy;
    case CommandId::Paste:
        return Icon::Paste;
    case CommandId::Rename:
        return Icon::Rename;
    case CommandId::Delete:
        return Icon::Delete;
    case CommandId::Undo:
        return Icon::Undo;
    case CommandId::NewTab:
    case CommandId::OpenInNewTab:
        return Icon::NewTab;
    case CommandId::CloseTab:
        return Icon::CloseTab;
    case CommandId::Open:
        return Icon::Open;
    case CommandId::OpenWith:
        return Icon::OpenWith;
    case CommandId::Pin:
        return Icon::Pin;
    case CommandId::Unpin:
        return Icon::Unpin;
    case CommandId::CopyPath:
        return Icon::Link;
    case CommandId::Properties:
        return Icon::Properties;
    case CommandId::ClassicMenu:
        return Icon::More;
    default:
        return std::nullopt;
    }
}

} // namespace

void Command::Run() const
{
    if (canExecute())
    {
        execute();
    }
}

CommandRegistry::CommandRegistry(winrt::com_ptr<FolderViewModel> folder,
                                 winrt::com_ptr<FileOperationsViewModel> files, ViewOptions& options,
                                 FolderTabs& tabs, TargetActions actions)
    : m_folder{std::move(folder)}, m_files{std::move(files)}, m_options{options},
      m_actions{std::move(actions)}
{
    AddNavigation();
    AddSorting();
    AddViews();
    AddFileOperations();
    AddTabs(tabs);
    AddTargetActions();
    for (Command& command : m_commands)
    {
        command.icon = IconOf(command.id);
    }
}

const std::vector<Command>& CommandRegistry::All() const noexcept
{
    return m_commands;
}

const Command& CommandRegistry::Find(CommandId id) const
{
    const auto command = std::ranges::find(m_commands, id, &Command::id);
    FAIL_FAST_IF(command == m_commands.end());
    return *command;
}

void CommandRegistry::Execute(CommandId id) const
{
    Find(id).Run();
}

void CommandRegistry::AddNavigation()
{
    const auto folder = m_folder;
    m_commands.push_back({CommandId::Back, L"Zurück",
                          Shortcut{VirtualKey::Left, VirtualKeyModifiers::Menu, L"Alt+Links"},
                          [folder] { return folder->CanGoBack(); }, [folder] { folder->GoBack(); }, Never});
    m_commands.push_back({CommandId::Forward, L"Vorwärts",
                          Shortcut{VirtualKey::Right, VirtualKeyModifiers::Menu, L"Alt+Rechts"},
                          [folder] { return folder->CanGoForward(); }, [folder] { folder->GoForward(); },
                          Never});
    m_commands.push_back({CommandId::Up, L"Übergeordneter Ordner",
                          Shortcut{VirtualKey::Up, VirtualKeyModifiers::Menu, L"Alt+Oben"},
                          [folder] { return folder->CanGoUp(); }, [folder] { folder->GoUp(); }, Never});
    m_commands.push_back({CommandId::Refresh, L"Aktualisieren",
                          Shortcut{VirtualKey::F5, VirtualKeyModifiers::None, L"F5"}, Always,
                          [folder] { folder->Refresh(); }, Never});
}

void CommandRegistry::AddSorting()
{
    const auto addKey = [this, folder = m_folder](CommandId id, const wchar_t* name, SortKey key) {
        m_commands.push_back({id, name, std::nullopt, Always,
                              [folder, key] { folder->Order({key, folder->Order().isDescending}); },
                              [folder, key] { return folder->Order().key == key; }});
    };
    addKey(CommandId::SortByName, L"Name", SortKey::Name);
    addKey(CommandId::SortByModified, L"Änderungsdatum", SortKey::Modified);
    addKey(CommandId::SortByType, L"Typ", SortKey::Type);
    addKey(CommandId::SortBySize, L"Größe", SortKey::Size);

    const auto addDirection = [this, folder = m_folder](CommandId id, const wchar_t* name,
                                                        bool isDescending) {
        m_commands.push_back(
            {id, name, std::nullopt, Always,
             [folder, isDescending] { folder->Order({folder->Order().key, isDescending}); },
             [folder, isDescending] { return folder->Order().isDescending == isDescending; }});
    };
    addDirection(CommandId::SortAscending, L"Aufsteigend", false);
    addDirection(CommandId::SortDescending, L"Absteigend", true);
}

void CommandRegistry::AddViews()
{
    const auto addMode = [this, &options = m_options](CommandId id, const wchar_t* name, ViewMode mode,
                                                      VirtualKey key, const wchar_t* shortcut) {
        m_commands.push_back(
            {id, name, Shortcut{key, VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift, shortcut},
             Always, [&options, mode] { options.Mode(mode); },
             [&options, mode] { return options.Mode() == mode; }});
    };
    addMode(CommandId::ViewTiles, L"Kacheln", ViewMode::Tiles, VirtualKey::Number1, L"Strg+Umschalt+1");
    addMode(CommandId::ViewList, L"Liste", ViewMode::List, VirtualKey::Number2, L"Strg+Umschalt+2");
    addMode(CommandId::ViewDetails, L"Details", ViewMode::Details, VirtualKey::Number3, L"Strg+Umschalt+3");

    const auto addSize = [this, &options = m_options](CommandId id, const wchar_t* name, VirtualKey key,
                                                      const wchar_t* shortcut, VirtualKey alternativeKey,
                                                      std::function<void()> execute) {
        m_commands.push_back({id, name, Shortcut{key, VirtualKeyModifiers::Control, shortcut, alternativeKey},
                              [&options] { return options.Mode() == ViewMode::Tiles; }, std::move(execute),
                              Never});
    };
    // The same factor in both directions, so that one step back leads to the size before.
    constexpr double Step = 1.15;
    addSize(CommandId::EnlargeTiles, L"Kacheln vergrößern", static_cast<VirtualKey>(VK_OEM_PLUS),
            L"Strg+Plus", VirtualKey::Add,
            [&options = m_options] { options.TileSize(options.TileSize() * Step); });
    addSize(CommandId::ShrinkTiles, L"Kacheln verkleinern", static_cast<VirtualKey>(VK_OEM_MINUS),
            L"Strg+Minus", VirtualKey::Subtract,
            [&options = m_options] { options.TileSize(options.TileSize() / Step); });
    addSize(CommandId::ResetTileSize, L"Normale Kachelgröße", VirtualKey::Number0, L"Strg+0",
            VirtualKey::NumberPad0, [&options = m_options] { options.ResetTileSize(); });
}

void CommandRegistry::AddFileOperations()
{
    using Model = FileOperationsViewModel;
    const auto add = [this, files = m_files](CommandId id, const wchar_t* name, Shortcut shortcut,
                                             bool (Model::*canExecute)() const, void (Model::*execute)()) {
        m_commands.push_back({id, name, std::move(shortcut),
                              [files, canExecute] { return ((*files).*canExecute)(); },
                              [files, execute] { ((*files).*execute)(); }, Never, true});
    };
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    add(CommandId::NewFolder, L"Neuer Ordner", {VirtualKey::N, Control | Shift, L"Strg+Umschalt+N"},
        &Model::CanCreate, &Model::CreateFolder);
    add(CommandId::Cut, L"Ausschneiden", {VirtualKey::X, Control, L"Strg+X"}, &Model::HasSelection,
        &Model::Cut);
    add(CommandId::Copy, L"Kopieren", {VirtualKey::C, Control, L"Strg+C"}, &Model::HasSelection,
        &Model::Copy);
    add(CommandId::Paste, L"Einfügen", {VirtualKey::V, Control, L"Strg+V"}, &Model::CanPaste, &Model::Paste);
    add(CommandId::Rename, L"Umbenennen", {VirtualKey::F2, VirtualKeyModifiers::None, L"F2"},
        &Model::CanRename, &Model::BeginRename);
    add(CommandId::Delete, L"In den Papierkorb", {VirtualKey::Delete, VirtualKeyModifiers::None, L"Entf"},
        &Model::HasSelection, &Model::Recycle);
    add(CommandId::DeletePermanently, L"Endgültig löschen", {VirtualKey::Delete, Shift, L"Umschalt+Entf"},
        &Model::HasSelection, &Model::DeletePermanently);
    add(CommandId::Undo, L"Rückgängig", {VirtualKey::Z, Control, L"Strg+Z"}, &Model::CanUndo, &Model::Undo);
}

void CommandRegistry::AddTabs(FolderTabs& tabs)
{
    const auto add = [&](CommandId id, const wchar_t* name, Shortcut shortcut,
                         std::function<bool()> canExecute, void (FolderTabs::*execute)()) {
        m_commands.push_back({id, name, std::move(shortcut), std::move(canExecute),
                              [&tabs, execute] { (tabs.*execute)(); }, Never});
    };
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    const auto hasSeveral = [&tabs] { return tabs.HasSeveral(); };
    add(CommandId::NewTab, L"Neuer Tab", {VirtualKey::T, Control, L"Strg+T"}, Always, &FolderTabs::OpenHome);
    add(CommandId::CloseTab, L"Tab schließen", {VirtualKey::W, Control, L"Strg+W"}, hasSeveral,
        &FolderTabs::CloseActive);
    add(CommandId::NextTab, L"Nächster Tab", {VirtualKey::Tab, Control, L"Strg+Tab"}, hasSeveral,
        &FolderTabs::ActivateNext);
    add(CommandId::PreviousTab, L"Vorheriger Tab", {VirtualKey::Tab, Control | Shift, L"Strg+Umschalt+Tab"},
        hasSeveral, &FolderTabs::ActivatePrevious);
}

void CommandRegistry::AddTargetActions()
{
    using Actions = TargetActions;
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    m_targetCommands = {
        // The list opens its entries itself.
        {CommandId::Open, L"Öffnen", Shortcut{VirtualKey::None, VirtualKeyModifiers::None, L"Eingabe"},
         &Actions::CanOpen, &Actions::Open},
        {CommandId::OpenInNewTab, L"In neuem Tab öffnen",
         Shortcut{VirtualKey::None, VirtualKeyModifiers::None, L"Mittelklick"}, &Actions::CanOpenInNewTab,
         &Actions::OpenInNewTab},
        {CommandId::OpenWith, L"Öffnen mit …", std::nullopt, &Actions::CanOpenWith, &Actions::OpenWith},
        {CommandId::Pin, L"An Schnellzugriff anheften", std::nullopt, &Actions::CanPin, &Actions::Pin},
        {CommandId::Unpin, L"Vom Schnellzugriff lösen", std::nullopt, &Actions::CanUnpin, &Actions::Unpin},
        {CommandId::CopyPath, L"Pfad kopieren", Shortcut{VirtualKey::C, Control | Shift, L"Strg+Umschalt+C"},
         &Actions::HasPaths, &Actions::CopyPath},
        {CommandId::Properties, L"Eigenschaften",
         Shortcut{VirtualKey::Enter, VirtualKeyModifiers::Menu, L"Alt+Eingabe"}, &Actions::HasPaths,
         &Actions::ShowProperties},
        {CommandId::ClassicMenu, L"Weitere Optionen", std::nullopt, &Actions::CanShowClassicMenu,
         &Actions::ShowClassicMenu},
    };
    // The shortcuts refer to the selection at the time when they are pressed.
    for (const TargetCommand& command : m_targetCommands)
    {
        m_commands.push_back(
            {command.id, command.name, command.shortcut,
             [this, can = command.canExecute] { return (m_actions.*can)(m_files->Target()); },
             [this, execute = command.execute] { (m_actions.*execute)(m_files->Target()); }, Never, true});
    }
}

Command CommandRegistry::ForTarget(CommandId id, ActionTarget target) const
{
    const auto found = std::ranges::find(m_targetCommands, id, &TargetCommand::id);
    FAIL_FAST_IF(found == m_targetCommands.end());
    Command command = Find(id);
    command.canExecute = [this, can = found->canExecute, target] { return (m_actions.*can)(target); };
    command.execute = [this, execute = found->execute, target] { (m_actions.*execute)(target); };
    return command;
}

} // namespace skerry
