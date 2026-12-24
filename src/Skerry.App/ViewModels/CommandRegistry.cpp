#include "pch.h"
#include "ViewModels/CommandRegistry.h"

#include "Language/Language.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/ShortcutText.h"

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

std::wstring Shortcut::Text() const
{
    return handledElsewhere.empty() ? DescribeKeys(modifiers, key) : handledElsewhere;
}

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
    const Texts& texts = CurrentTexts();
    const auto folder = m_folder;
    m_commands.push_back({CommandId::Back, texts.back(),
                          Shortcut{VirtualKey::Left, VirtualKeyModifiers::Menu},
                          [folder] { return folder->CanGoBack(); }, [folder] { folder->GoBack(); }, Never});
    m_commands.push_back(
        {CommandId::Forward, texts.forward(), Shortcut{VirtualKey::Right, VirtualKeyModifiers::Menu},
         [folder] { return folder->CanGoForward(); }, [folder] { folder->GoForward(); }, Never});
    m_commands.push_back({CommandId::Up, texts.up(), Shortcut{VirtualKey::Up, VirtualKeyModifiers::Menu},
                          [folder] { return folder->CanGoUp(); }, [folder] { folder->GoUp(); }, Never});
    m_commands.push_back({CommandId::Refresh, texts.refresh(),
                          Shortcut{VirtualKey::F5, VirtualKeyModifiers::None}, Always,
                          [folder] { folder->Refresh(); }, Never});
}

void CommandRegistry::AddSorting()
{
    const Texts& texts = CurrentTexts();
    const auto addKey = [this, folder = m_folder](CommandId id, const wchar_t* name, SortKey key) {
        m_commands.push_back({id, name, std::nullopt, Always,
                              [folder, key] { folder->Order({key, folder->Order().isDescending}); },
                              [folder, key] { return folder->Order().key == key; }});
    };
    addKey(CommandId::SortByName, texts.name(), SortKey::Name);
    addKey(CommandId::SortByModified, texts.modified(), SortKey::Modified);
    addKey(CommandId::SortByType, texts.type(), SortKey::Type);
    addKey(CommandId::SortBySize, texts.size(), SortKey::Size);

    const auto addDirection = [this, folder = m_folder](CommandId id, const wchar_t* name,
                                                        bool isDescending) {
        m_commands.push_back(
            {id, name, std::nullopt, Always,
             [folder, isDescending] { folder->Order({folder->Order().key, isDescending}); },
             [folder, isDescending] { return folder->Order().isDescending == isDescending; }});
    };
    addDirection(CommandId::SortAscending, texts.ascending(), false);
    addDirection(CommandId::SortDescending, texts.descending(), true);
}

void CommandRegistry::AddViews()
{
    const Texts& texts = CurrentTexts();
    const auto addMode = [this, &options = m_options](CommandId id, const wchar_t* name, ViewMode mode,
                                                      VirtualKey key) {
        m_commands.push_back(
            {id, name, Shortcut{key, VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift}, Always,
             [&options, mode] { options.Mode(mode); }, [&options, mode] { return options.Mode() == mode; }});
    };
    addMode(CommandId::ViewTiles, texts.tiles(), ViewMode::Tiles, VirtualKey::Number1);
    addMode(CommandId::ViewList, texts.list(), ViewMode::List, VirtualKey::Number2);
    addMode(CommandId::ViewDetails, texts.details(), ViewMode::Details, VirtualKey::Number3);

    const auto addSize = [this, &options = m_options](CommandId id, const wchar_t* name, VirtualKey key,
                                                      VirtualKey alternativeKey,
                                                      std::function<void()> execute) {
        m_commands.push_back({id, name, Shortcut{key, VirtualKeyModifiers::Control, {}, alternativeKey},
                              [&options] { return options.Mode() == ViewMode::Tiles; }, std::move(execute),
                              Never});
    };
    // The same factor in both directions, so that one step back leads to the size before.
    constexpr double Step = 1.15;
    addSize(CommandId::EnlargeTiles, texts.enlargeTiles(), static_cast<VirtualKey>(VK_OEM_PLUS),
            VirtualKey::Add, [&options = m_options] { options.TileSize(options.TileSize() * Step); });
    addSize(CommandId::ShrinkTiles, texts.shrinkTiles(), static_cast<VirtualKey>(VK_OEM_MINUS),
            VirtualKey::Subtract, [&options = m_options] { options.TileSize(options.TileSize() / Step); });
    addSize(CommandId::ResetTileSize, texts.resetTileSize(), VirtualKey::Number0, VirtualKey::NumberPad0,
            [&options = m_options] { options.ResetTileSize(); });
}

void CommandRegistry::AddFileOperations()
{
    const Texts& texts = CurrentTexts();
    using Model = FileOperationsViewModel;
    const auto add = [this, files = m_files](CommandId id, const wchar_t* name, Shortcut shortcut,
                                             bool (Model::*canExecute)() const, void (Model::*execute)()) {
        m_commands.push_back({id, name, std::move(shortcut),
                              [files, canExecute] { return ((*files).*canExecute)(); },
                              [files, execute] { ((*files).*execute)(); }, Never, true});
    };
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    add(CommandId::NewFolder, texts.newFolder(), {VirtualKey::N, Control | Shift}, &Model::CanCreate,
        &Model::CreateFolder);
    add(CommandId::Cut, texts.cut(), {VirtualKey::X, Control}, &Model::HasSelection, &Model::Cut);
    add(CommandId::Copy, texts.copy(), {VirtualKey::C, Control}, &Model::HasSelection, &Model::Copy);
    add(CommandId::Paste, texts.paste(), {VirtualKey::V, Control}, &Model::CanPaste, &Model::Paste);
    add(CommandId::Rename, texts.rename(), {VirtualKey::F2, VirtualKeyModifiers::None}, &Model::CanRename,
        &Model::BeginRename);
    add(CommandId::Delete, texts.recycle(), {VirtualKey::Delete, VirtualKeyModifiers::None},
        &Model::HasSelection, &Model::Recycle);
    add(CommandId::DeletePermanently, texts.deletePermanently(), {VirtualKey::Delete, Shift},
        &Model::HasSelection, &Model::DeletePermanently);
    add(CommandId::Undo, texts.undo(), {VirtualKey::Z, Control}, &Model::CanUndo, &Model::Undo);
}

void CommandRegistry::AddTabs(FolderTabs& tabs)
{
    const Texts& texts = CurrentTexts();
    const auto add = [&](CommandId id, const wchar_t* name, Shortcut shortcut,
                         std::function<bool()> canExecute, void (FolderTabs::*execute)()) {
        m_commands.push_back({id, name, std::move(shortcut), std::move(canExecute),
                              [&tabs, execute] { (tabs.*execute)(); }, Never});
    };
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    const auto hasSeveral = [&tabs] { return tabs.HasSeveral(); };
    add(CommandId::NewTab, texts.newTab(), {VirtualKey::T, Control}, Always, &FolderTabs::OpenHome);
    add(CommandId::CloseTab, texts.closeTab(), {VirtualKey::W, Control}, hasSeveral,
        &FolderTabs::CloseActive);
    add(CommandId::NextTab, texts.nextTab(), {VirtualKey::Tab, Control}, hasSeveral,
        &FolderTabs::ActivateNext);
    add(CommandId::PreviousTab, texts.previousTab(), {VirtualKey::Tab, Control | Shift}, hasSeveral,
        &FolderTabs::ActivatePrevious);
}

void CommandRegistry::AddTargetActions()
{
    const Texts& texts = CurrentTexts();
    using Actions = TargetActions;
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    m_targetCommands = {
        // The list opens its entries itself.
        {CommandId::Open, texts.open(),
         Shortcut{VirtualKey::None, VirtualKeyModifiers::None, CurrentTexts().enterKey()}, &Actions::CanOpen,
         &Actions::Open},
        {CommandId::OpenInNewTab, texts.openInNewTab(),
         Shortcut{VirtualKey::None, VirtualKeyModifiers::None, CurrentTexts().middleClick()},
         &Actions::CanOpenInNewTab, &Actions::OpenInNewTab},
        {CommandId::OpenWith, texts.openWith(), std::nullopt, &Actions::CanOpenWith, &Actions::OpenWith},
        {CommandId::Pin, texts.pin(), std::nullopt, &Actions::CanPin, &Actions::Pin},
        {CommandId::Unpin, texts.unpin(), std::nullopt, &Actions::CanUnpin, &Actions::Unpin},
        {CommandId::CopyPath, texts.copyPath(), Shortcut{VirtualKey::C, Control | Shift}, &Actions::HasPaths,
         &Actions::CopyPath},
        {CommandId::Properties, texts.properties(), Shortcut{VirtualKey::Enter, VirtualKeyModifiers::Menu},
         &Actions::HasPaths, &Actions::ShowProperties},
        {CommandId::ClassicMenu, texts.classicMenu(), std::nullopt, &Actions::CanShowClassicMenu,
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
