#include "pch.h"
#include "ViewModels/CommandRegistry.h"

#include "Language/Language.h"
#include "ViewModels/ThumbnailBitmap.h"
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
    case CommandId::Preview:
        return Icon::Pictures;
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
    case CommandId::ShowInFolder:
        return Icon::Folder;
    case CommandId::ShowTarget:
        return Icon::Folder;
    case CommandId::RunAsAdministrator:
        return Icon::Administrator;
    case CommandId::OpenTerminal:
        return Icon::Terminal;
    case CommandId::CreateLink:
        return Icon::Shortcut;
    case CommandId::OpenWith:
        return Icon::OpenWith;
    case CommandId::Pin:
        return Icon::Pin;
    case CommandId::Unpin:
        return Icon::Unpin;
    case CommandId::AddToHub:
        return Icon::Hub;
    case CommandId::ChangeLook:
        return Icon::Look;
    case CommandId::OpenBeside:
    case CommandId::SplitView:
        return Icon::Split;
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
        if (command.id)
        {
            command.icon = IconOf(*command.id);
        }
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
    // In a text field, this key deletes a letter.
    constexpr bool IsForFiles = true;
    m_commands.push_back(
        {CommandId::BackFromFiles, texts.back(), Shortcut{VirtualKey::Back, VirtualKeyModifiers::None},
         [folder] { return folder->CanGoBack(); }, [folder] { folder->GoBack(); }, Never, IsForFiles});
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
        m_commands.push_back(
            {id, name, std::nullopt, Always,
             [folder, key] { folder->Order({key, folder->Arrangement().order.isDescending}); },
             [folder, key] { return folder->Arrangement().order.key == key; }});
    };
    addKey(CommandId::SortByName, texts.name(), SortKey::Name);
    addKey(CommandId::SortByModified, texts.modified(), SortKey::Modified);
    addKey(CommandId::SortByType, texts.type(), SortKey::Type);
    addKey(CommandId::SortBySize, texts.size(), SortKey::Size);

    const auto addDirection = [this, folder = m_folder](CommandId id, const wchar_t* name,
                                                        bool isDescending) {
        m_commands.push_back(
            {id, name, std::nullopt, Always,
             [folder, isDescending] { folder->Order({folder->Arrangement().order.key, isDescending}); },
             [folder, isDescending] { return folder->Arrangement().order.isDescending == isDescending; }});
    };
    addDirection(CommandId::SortAscending, texts.ascending(), false);
    addDirection(CommandId::SortDescending, texts.descending(), true);
}

void CommandRegistry::AddViews()
{
    const Texts& texts = CurrentTexts();
    const auto addMode = [this, folder = m_folder](CommandId id, const wchar_t* name, ViewMode mode,
                                                   VirtualKey key) {
        m_commands.push_back({id, name,
                              Shortcut{key, VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift},
                              Always, [folder, mode] { folder->Mode(mode); },
                              [folder, mode] { return folder->Arrangement().mode == mode; }});
    };
    addMode(CommandId::ViewTiles, texts.tiles(), ViewMode::Tiles, VirtualKey::Number1);
    addMode(CommandId::ViewList, texts.list(), ViewMode::List, VirtualKey::Number2);
    addMode(CommandId::ViewDetails, texts.details(), ViewMode::Details, VirtualKey::Number3);

    const auto addSize = [this, folder = m_folder, &options = m_options](
                             CommandId id, const wchar_t* name, VirtualKey key, VirtualKey alternativeKey,
                             void (ViewOptions::*change)(SizeKind)) {
        m_commands.push_back(
            {id, name, Shortcut{key, VirtualKeyModifiers::Control, {}, alternativeKey}, Always,
             [folder, &options, change] { (options.*change)(EntrySizeIn(folder->Arrangement().mode)); },
             Never});
    };
    addSize(CommandId::Enlarge, texts.enlarge(), static_cast<VirtualKey>(VK_OEM_PLUS), VirtualKey::Add,
            &ViewOptions::Enlarge);
    addSize(CommandId::Shrink, texts.shrink(), static_cast<VirtualKey>(VK_OEM_MINUS), VirtualKey::Subtract,
            &ViewOptions::Shrink);
    addSize(CommandId::ResetSize, texts.resetSize(), VirtualKey::Number0, VirtualKey::NumberPad0,
            &ViewOptions::ResetSize);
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
    add(CommandId::Cut, texts.cut(), {VirtualKey::X, Control}, &Model::CanChangeSelection, &Model::Cut);
    add(CommandId::Copy, texts.copy(), {VirtualKey::C, Control}, &Model::HasSelection, &Model::Copy);
    add(CommandId::Paste, texts.paste(), {VirtualKey::V, Control}, &Model::CanPaste, &Model::Paste);
    add(CommandId::Rename, texts.rename(), {VirtualKey::F2, VirtualKeyModifiers::None}, &Model::CanRename,
        &Model::BeginRename);
    // The list handles the space bar, because it also belongs to names that the user types.
    add(CommandId::Preview, texts.preview(), {VirtualKey::None, VirtualKeyModifiers::None, texts.spaceKey()},
        &Model::CanPreview, &Model::Preview);
    add(CommandId::Delete, texts.recycle(), {VirtualKey::Delete, VirtualKeyModifiers::None},
        &Model::CanChangeSelection, &Model::Recycle);
    add(CommandId::DeletePermanently, texts.deletePermanently(), {VirtualKey::Delete, Shift},
        &Model::CanChangeSelection, &Model::DeletePermanently);
    add(CommandId::InvertSelection, texts.invertSelection(), {VirtualKey::A, Control | Shift},
        &Model::CanSelect, &Model::InvertSelection);
    m_commands.push_back({CommandId::CreateLink, texts.createLink(), std::nullopt,
                          [files = m_files] { return files->HasSelection() && files->CanCreate(); },
                          [files = m_files] { files->CreateLinks(); }, Never, true});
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
    add(
        CommandId::ReopenTab, texts.reopenTab(), {VirtualKey::T, Control | Shift},
        [&tabs] { return tabs.CanReopen(); }, &FolderTabs::ReopenClosed);
    m_commands.push_back({CommandId::SplitView, texts.splitView(),
                          Shortcut{VirtualKey::F9, VirtualKeyModifiers::None}, Always,
                          [&tabs] { tabs.ToggleSplit(); }, [&tabs] { return tabs.Beside() != nullptr; }});
    add(
        CommandId::SwitchPane, texts.switchPane(), {VirtualKey::F6, VirtualKeyModifiers::None},
        [&tabs] { return tabs.Beside() != nullptr; }, &FolderTabs::ActivateBeside);
    constexpr int Keys = 9;
    for (int number = 1; number <= Keys; ++number)
    {
        // As in browsers, the last key leads to the last tab.
        const size_t index = number == Keys ? FolderTabs::Last : static_cast<size_t>(number) - 1;
        const auto key = static_cast<VirtualKey>(static_cast<int>(VirtualKey::Number0) + number);
        m_commands.push_back({std::nullopt, texts.goToTab(), Shortcut{key, Control}, hasSeveral,
                              [&tabs, index] { tabs.ActivateAt(index); }, Never});
    }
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
        {CommandId::ShowInFolder, texts.showInFolder(), std::nullopt, &Actions::CanShowInFolder,
         &Actions::ShowInFolder},
        {CommandId::ShowTarget, texts.openTargetLocation(), std::nullopt, &Actions::IsLink,
         &Actions::ShowTarget},
        {CommandId::RunAsAdministrator, texts.runAsAdministrator(), std::nullopt, &Actions::IsProgram,
         &Actions::RunAsAdministrator},
        {CommandId::OpenTerminal, texts.openTerminal(), std::nullopt, &Actions::CanOpenTerminal,
         &Actions::OpenTerminal},
        {CommandId::OpenInNewTab, texts.openInNewTab(),
         Shortcut{VirtualKey::None, VirtualKeyModifiers::None, CurrentTexts().middleClick()},
         &Actions::CanOpenInNewTab, &Actions::OpenInNewTab},
        {CommandId::OpenBeside, texts.openBeside(), std::nullopt, &Actions::CanOpenInNewTab,
         &Actions::OpenBeside},
        {CommandId::OpenWith, texts.openWith(), std::nullopt, &Actions::CanOpenWith, &Actions::OpenWith},
        {CommandId::Pin, texts.pin(), Shortcut{VirtualKey::D, Control}, &Actions::CanPin, &Actions::Pin},
        {CommandId::Unpin, texts.unpin(), std::nullopt, &Actions::CanUnpin, &Actions::Unpin},
        {CommandId::AddToHub, texts.addToHub(), std::nullopt, &Actions::CanAddToHub, &Actions::AddToHub},
        {CommandId::ChangeLook, texts.changeLook(), std::nullopt, &Actions::CanChangeLook,
         &Actions::ChangeLook},
        {CommandId::CopyPath, texts.copyPath(), Shortcut{VirtualKey::C, Control | Shift}, &Actions::HasPaths,
         &Actions::CopyPath},
        {CommandId::Properties, texts.properties(), Shortcut{VirtualKey::Enter, VirtualKeyModifiers::Menu},
         &Actions::HasOneFolder, &Actions::ShowProperties},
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

Command CommandRegistry::ForNewFile(NewFileType type) const
{
    const std::wstring name = type.name;
    return {.name = name,
            .canExecute = [files = m_files] { return files->CanCreate(); },
            .execute = [files = m_files, type = std::move(type)] { files->CreateFile(type); },
            .isChecked = Never};
}

Command CommandRegistry::ForProgram(ProgramChoice program, ActionTarget target) const
{
    return {.name = program.name,
            .canExecute = Always,
            .execute = [this, id = program.id,
                        target = std::move(target)] { m_actions.OpenWithProgram(target, id); },
            .isChecked = Never,
            .image = program.icon ? CreateBitmap(*program.icon) : nullptr};
}

Command CommandRegistry::ForForeignEntry(const ForeignEntry& entry) const
{
    return {.name = entry.text,
            .canExecute = [isEnabled = entry.isEnabled] { return isEnabled; },
            .execute = [this, command = entry.command] { m_actions.RunForeignEntry(command); },
            .isChecked = [isChecked = entry.isChecked] { return isChecked; },
            .image = entry.icon ? CreateBitmap(*entry.icon) : nullptr};
}

const TargetActions& CommandRegistry::Actions() const noexcept
{
    return m_actions;
}

} // namespace skerry
