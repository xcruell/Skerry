#include "pch.h"
#include "ViewModels/CommandRegistry.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Themes/PictureBitmap.h"
#include "ViewModels/FolderTabs.h"
#include "Slipway/Commands/KeyNames.h"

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

constexpr std::pair<slipway::CommandName, slipway::IconName> Icons[]{
    {CommandId::Back, Icon::Back},
    {CommandId::Forward, Icon::Forward},
    {CommandId::Up, Icon::Up},
    {CommandId::Refresh, Icon::Refresh},
    {CommandId::NewFolder, Icon::NewFolder},
    {CommandId::Cut, Icon::Cut},
    {CommandId::Copy, Icon::Copy},
    {CommandId::Paste, Icon::Paste},
    {CommandId::Rename, Icon::Rename},
    {CommandId::BulkRename, Icon::BulkRename},
    {CommandId::PackAsZip, Icon::Archive},
    {CommandId::Unpack, Icon::Archive},
    {CommandId::Preview, Icon::Pictures},
    {CommandId::Delete, Icon::Delete},
    {CommandId::Undo, Icon::Undo},
    {CommandId::NewTab, Icon::NewTab},
    {CommandId::CloseTab, Icon::CloseTab},
    {CommandId::SplitView, Icon::Split},
    {CommandId::Open, Icon::Open},
    {CommandId::ShowInFolder, Icon::Folder},
    {CommandId::ShowTarget, Icon::Folder},
    {CommandId::RunAsAdministrator, Icon::Administrator},
    {CommandId::OpenInCalloo, Icon::Calloo},
    {CommandId::OpenInMirrie, Icon::Mirrie},
    {CommandId::EditInTystie, Icon::Tystie},
    {CommandId::OpenTerminal, Icon::Terminal},
    {CommandId::OpenRecycleBin, Icon::RecycleBin},
    {CommandId::Eject, Icon::Eject},
    {CommandId::DisconnectDrive, Icon::NetworkDrive},
    {CommandId::ConnectNetworkDrive, Icon::NetworkDrive},
    {CommandId::ThisPc, Icon::ThisPc},
    {CommandId::StorageUse, Icon::StorageUse},
    {CommandId::FindDuplicates, Icon::Duplicates},
    {CommandId::CompareFolders, Icon::CompareFolders},
    {CommandId::CreateLink, Icon::Shortcut},
    {CommandId::OpenInNewTab, Icon::NewTab},
    {CommandId::OpenInNewWindow, Icon::Open},
    {CommandId::OpenBeside, Icon::Split},
    {CommandId::OpenWith, Icon::OpenWith},
    {CommandId::Pin, Icon::Pin},
    {CommandId::Unpin, Icon::Unpin},
    {CommandId::AddToHub, Icon::Hub},
    {CommandId::ChangeLook, Icon::Look},
    {CommandId::CopyPath, Icon::Link},
    {CommandId::Properties, Icon::Properties},
    {CommandId::ClassicMenu, Icon::More},
};

std::optional<slipway::IconName> IconOf(slipway::CommandName id)
{
    const auto found = std::ranges::find(Icons, id, [](const auto& entry) { return entry.first; });
    return found == std::end(Icons) ? std::nullopt : std::optional{found->second};
}

// Windows has none for its command lines, which it only shows while Shift is held.
std::optional<slipway::IconName> MissingIconOf(const ForeignEntry& entry)
{
    constexpr const wchar_t* CommandLines[]{L"Powershell", L"cmd", L"WSL"};
    const bool isCommandLine = std::ranges::any_of(
        CommandLines, [&](const wchar_t* verb) { return _wcsicmp(verb, entry.verb.c_str()) == 0; });
    return isCommandLine ? std::optional{Icon::CommandLine} : std::nullopt;
}

} // namespace

CommandRegistry::CommandRegistry(winrt::com_ptr<FolderViewModel> folder,
                                 winrt::com_ptr<FileOperationsViewModel> files, ViewOptions& options,
                                 FolderTabs& tabs, TargetActions actions, slipway::CustomShortcuts& shortcuts)
    : m_folder{std::move(folder)}, m_files{std::move(files)}, m_options{options},
      m_actions{std::move(actions)}, m_shortcuts{shortcuts}
{
    AddNavigation();
    AddSorting();
    AddViews();
    AddFileOperations();
    AddTabs(tabs);
    AddTargetActions();
    for (slipway::Command& command : m_commands)
    {
        if (command.id)
        {
            command.icon = IconOf(*command.id);
            command.standardShortcut = command.shortcut;
        }
    }
    ApplyShortcuts();
    // Views that show or register the shortcuts are created later, so they hear about a change later too.
    m_shortcutsChanged = m_shortcuts.Changed([this] { ApplyShortcuts(); });
}

CommandRegistry::~CommandRegistry()
{
    m_shortcuts.Changed(m_shortcutsChanged);
}

void CommandRegistry::ApplyShortcuts()
{
    for (slipway::Command& command : m_commands)
    {
        if (command.id)
        {
            m_shortcuts.Apply(command);
        }
    }
}

const std::vector<slipway::Command>& CommandRegistry::All() const noexcept
{
    return m_commands;
}

const slipway::Command& CommandRegistry::Find(slipway::CommandName id) const
{
    const auto command = std::ranges::find(m_commands, id, &slipway::Command::id);
    FAIL_FAST_IF(command == m_commands.end());
    return *command;
}

void CommandRegistry::Execute(slipway::CommandName id) const
{
    Find(id).Run();
}

void CommandRegistry::AddNavigation()
{
    const Texts& texts = CurrentTexts();
    const auto folder = m_folder;
    m_commands.push_back({CommandId::Back, texts.back(),
                          slipway::Shortcut{VirtualKey::Left, VirtualKeyModifiers::Menu},
                          [folder] { return folder->CanGoBack(); }, [folder] { folder->GoBack(); }, Never});
    // In a text field, this key deletes a letter.
    constexpr bool IsForFiles = true;
    m_commands.push_back({CommandId::BackFromFiles, texts.back(),
                          slipway::Shortcut{VirtualKey::Back, VirtualKeyModifiers::None},
                          [folder] { return folder->CanGoBack(); }, [folder] { folder->GoBack(); }, Never,
                          IsForFiles});
    m_commands.push_back(
        {CommandId::Forward, texts.forward(), slipway::Shortcut{VirtualKey::Right, VirtualKeyModifiers::Menu},
         [folder] { return folder->CanGoForward(); }, [folder] { folder->GoForward(); }, Never});
    m_commands.push_back({CommandId::Up, slipway::CurrentTexts().up(),
                          slipway::Shortcut{VirtualKey::Up, VirtualKeyModifiers::Menu},
                          [folder] { return folder->CanGoUp(); }, [folder] { folder->GoUp(); }, Never});
    m_commands.push_back({CommandId::Refresh, texts.refresh(),
                          slipway::Shortcut{VirtualKey::F5, VirtualKeyModifiers::None}, Always,
                          [folder] { folder->Refresh(); }, Never});
}

void CommandRegistry::AddSorting()
{
    const Texts& texts = CurrentTexts();
    const auto addKey = [this, folder = m_folder](slipway::CommandName id, const wchar_t* name,
                                                  slipway::SortKey key) {
        m_commands.push_back(
            {id, name, std::nullopt, Always,
             [folder, key] { folder->Order({key, folder->Arrangement().order.isDescending}); },
             [folder, key] { return folder->Arrangement().order.key == key; }});
    };
    addKey(CommandId::SortByName, slipway::CurrentTexts().name(), slipway::SortKey::Name);
    addKey(CommandId::SortByModified, slipway::CurrentTexts().modified(), slipway::SortKey::Modified);
    addKey(CommandId::SortByType, texts.type(), slipway::SortKey::Type);
    addKey(CommandId::SortBySize, slipway::CurrentTexts().size(), slipway::SortKey::Size);

    const auto addDirection = [this, folder = m_folder](slipway::CommandName id, const wchar_t* name,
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
    const auto addMode = [this, folder = m_folder](slipway::CommandName id, const wchar_t* name,
                                                   ViewMode mode, VirtualKey key) {
        m_commands.push_back(
            {id, name, slipway::Shortcut{key, VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift},
             Always, [folder, mode] { folder->Mode(mode); },
             [folder, mode] { return folder->Arrangement().mode == mode; }});
    };
    addMode(CommandId::ViewTiles, texts.tiles(), ViewMode::Tiles, VirtualKey::Number1);
    addMode(CommandId::ViewList, texts.list(), ViewMode::List, VirtualKey::Number2);
    addMode(CommandId::ViewDetails, texts.details(), ViewMode::Details, VirtualKey::Number3);

    m_commands.push_back({CommandId::ShowHiddenFiles, texts.showHiddenFiles(),
                          slipway::Shortcut{VirtualKey::H, VirtualKeyModifiers::Control}, Always,
                          [folder = m_folder] { folder->ToggleHiddenFiles(); },
                          [folder = m_folder] { return folder->ShowsHiddenFiles(); }});

    const auto addSize = [this, folder = m_folder, &options = m_options](
                             slipway::CommandName id, const wchar_t* name, VirtualKey key,
                             VirtualKey alternativeKey, void (ViewOptions::*change)(SizeKind)) {
        m_commands.push_back(
            {id, name, slipway::Shortcut{key, VirtualKeyModifiers::Control, {}, alternativeKey}, Always,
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
    const auto add = [this, files = m_files](slipway::CommandName id, const wchar_t* name,
                                             std::optional<slipway::Shortcut> shortcut,
                                             bool (Model::*canExecute)() const, void (Model::*execute)()) {
        m_commands.push_back({id, name, std::move(shortcut),
                              [files, canExecute] { return ((*files).*canExecute)(); },
                              [files, execute] { ((*files).*execute)(); }, Never, true});
    };
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    add(CommandId::NewFolder, slipway::CurrentTexts().newFolder(),
        slipway::Shortcut{VirtualKey::N, Control | Shift}, &Model::CanCreate, &Model::CreateFolder);
    add(CommandId::Cut, texts.cut(), slipway::Shortcut{VirtualKey::X, Control}, &Model::CanChangeSelection,
        &Model::Cut);
    add(CommandId::Copy, texts.copy(), slipway::Shortcut{VirtualKey::C, Control}, &Model::HasSelection,
        &Model::Copy);
    add(CommandId::Paste, texts.paste(), slipway::Shortcut{VirtualKey::V, Control}, &Model::CanPaste,
        &Model::Paste);
    add(CommandId::Rename, texts.rename(), slipway::Shortcut{VirtualKey::F2, VirtualKeyModifiers::None},
        &Model::CanRename, &Model::BeginRename);
    // The list handles the space bar, because it also belongs to names that the user types.
    add(CommandId::Preview, texts.preview(),
        slipway::Shortcut{VirtualKey::None, VirtualKeyModifiers::None, slipway::CurrentTexts().spaceKey()},
        &Model::CanPreview, &Model::Preview);
    add(CommandId::Delete, texts.recycle(), slipway::Shortcut{VirtualKey::Delete, VirtualKeyModifiers::None},
        &Model::CanChangeSelection, &Model::Recycle);
    add(CommandId::DeletePermanently, texts.deletePermanently(), slipway::Shortcut{VirtualKey::Delete, Shift},
        &Model::CanChangeSelection, &Model::DeletePermanently);
    add(CommandId::InvertSelection, texts.invertSelection(),
        slipway::Shortcut{VirtualKey::A, Control | Shift}, &Model::CanSelect, &Model::InvertSelection);
    m_commands.push_back({CommandId::CreateLink, texts.createLink(), std::nullopt,
                          [files = m_files] { return files->HasSelection() && files->CanCreate(); },
                          [files = m_files] { files->CreateLinks(); }, Never, true});
    add(CommandId::BulkRename, texts.bulkRename(), std::nullopt, &Model::CanBulkRename,
        &Model::BeginBulkRename);
    add(CommandId::PackAsZip, texts.packAsZip(), std::nullopt, &Model::CanPack, &Model::Pack);
    add(CommandId::Unpack, texts.unpack(), std::nullopt, &Model::CanUnpack, &Model::Unpack);
    add(CommandId::Undo, texts.undo(), slipway::Shortcut{VirtualKey::Z, Control}, &Model::CanUndo,
        &Model::Undo);
}

void CommandRegistry::AddTabs(FolderTabs& tabs)
{
    const Texts& texts = CurrentTexts();
    const auto add = [&](slipway::CommandName id, const wchar_t* name, slipway::Shortcut shortcut,
                         std::function<bool()> canExecute, void (FolderTabs::*execute)()) {
        m_commands.push_back({id, name, std::move(shortcut), std::move(canExecute),
                              [&tabs, execute] { (tabs.*execute)(); }, Never});
    };
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    const auto hasSeveral = [&tabs] { return tabs.HasSeveral(); };
    add(CommandId::NewTab, slipway::CurrentTexts().newTab(), {VirtualKey::T, Control}, Always,
        &FolderTabs::OpenHome);
    add(CommandId::CloseTab, slipway::CurrentTexts().closeTab(), {VirtualKey::W, Control}, hasSeveral,
        &FolderTabs::CloseActive);
    add(CommandId::NextTab, texts.nextTab(), {VirtualKey::Tab, Control}, hasSeveral,
        &FolderTabs::ActivateNext);
    add(CommandId::PreviousTab, texts.previousTab(), {VirtualKey::Tab, Control | Shift}, hasSeveral,
        &FolderTabs::ActivatePrevious);
    add(
        CommandId::ReopenTab, texts.reopenTab(), {VirtualKey::T, Control | Shift},
        [&tabs] { return tabs.CanReopen(); }, &FolderTabs::ReopenClosed);
    m_commands.push_back({CommandId::SplitView, slipway::CurrentTexts().splitView(),
                          slipway::Shortcut{VirtualKey::F9, VirtualKeyModifiers::None}, Always,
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
        m_commands.push_back({std::nullopt, texts.goToTab(), slipway::Shortcut{key, Control}, hasSeveral,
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
        {CommandId::Open, CurrentTexts().open(),
         slipway::Shortcut{VirtualKey::None, VirtualKeyModifiers::None, slipway::CurrentTexts().enterKey()},
         &Actions::CanOpen, &Actions::Open},
        {CommandId::ShowInFolder, texts.showInFolder(), std::nullopt, &Actions::CanShowInFolder,
         &Actions::ShowInFolder},
        {CommandId::ShowTarget, texts.openTargetLocation(), std::nullopt, &Actions::IsLink,
         &Actions::ShowTarget},
        {CommandId::RunAsAdministrator, texts.runAsAdministrator(), std::nullopt, &Actions::IsProgram,
         &Actions::RunAsAdministrator},
        {CommandId::OpenInCalloo, texts.openInCalloo(), std::nullopt, &Actions::CanOpenInCalloo,
         &Actions::OpenInCalloo},
        {CommandId::OpenInMirrie, texts.openInMirrie(), std::nullopt, &Actions::CanOpenInMirrie,
         &Actions::OpenInMirrie},
        {CommandId::EditInTystie, texts.editInTystie(), std::nullopt, &Actions::CanEditInTystie,
         &Actions::EditInTystie},
        {CommandId::OpenTerminal, texts.openTerminal(), std::nullopt, &Actions::CanOpenTerminal,
         &Actions::OpenTerminal},
        {CommandId::OpenInNewTab, texts.openInNewTab(),
         slipway::Shortcut{VirtualKey::None, VirtualKeyModifiers::None, CurrentTexts().middleClick()},
         &Actions::CanOpenInNewTab, &Actions::OpenInNewTab},
        {CommandId::OpenInNewWindow, texts.openInNewWindow(), std::nullopt, &Actions::CanOpenInNewTab,
         &Actions::OpenInNewWindow},
        {CommandId::OpenBeside, texts.openBeside(), std::nullopt, &Actions::CanOpenInNewTab,
         &Actions::OpenBeside},
        {CommandId::OpenWith, texts.openWith(), std::nullopt, &Actions::CanOpenWith, &Actions::OpenWith},
        {CommandId::Eject, texts.eject(), std::nullopt, &Actions::CanEject, &Actions::Eject},
        {CommandId::DisconnectDrive, texts.disconnectDrive(), std::nullopt, &Actions::CanDisconnect,
         &Actions::Disconnect},
        {CommandId::Pin, texts.pin(), slipway::Shortcut{VirtualKey::D, Control}, &Actions::CanPin,
         &Actions::Pin},
        {CommandId::Unpin, texts.unpin(), std::nullopt, &Actions::CanUnpin, &Actions::Unpin},
        {CommandId::AddToHub, texts.addToHub(), std::nullopt, &Actions::CanAddToHub, &Actions::AddToHub},
        {CommandId::ChangeLook, texts.changeLook(), std::nullopt, &Actions::CanChangeLook,
         &Actions::ChangeLook},
        {CommandId::StorageUse, texts.storageUse(), std::nullopt, &Actions::CanMeasure, &Actions::Measure},
        {CommandId::FindDuplicates, texts.findDuplicates(), std::nullopt, &Actions::CanMeasure,
         &Actions::FindDuplicates},
        {CommandId::CompareFolders, texts.compareFolders(), std::nullopt, &Actions::CanCompare,
         &Actions::Compare},
        {CommandId::CopyPath, texts.copyPath(), slipway::Shortcut{VirtualKey::C, Control | Shift},
         &Actions::HasPaths, &Actions::CopyPath},
        {CommandId::Properties, texts.properties(),
         slipway::Shortcut{VirtualKey::Enter, VirtualKeyModifiers::Menu}, &Actions::CanShowProperties,
         &Actions::ShowProperties},
        {CommandId::ClassicMenu, texts.classicMenu(), std::nullopt, &Actions::CanShowClassicMenu,
         &Actions::ShowClassicMenu},
    };
    m_commands.push_back({CommandId::OpenRecycleBin, texts.openRecycleBin(), std::nullopt, Always,
                          [this] { m_actions.OpenRecycleBin(); }, Never});
    m_commands.push_back({CommandId::ThisPc, CurrentTexts().thisPc(), std::nullopt, Always,
                          [this] { m_actions.ShowThisPc(); }, Never});
    m_commands.push_back({CommandId::ConnectNetworkDrive, texts.connectNetworkDrive(), std::nullopt, Always,
                          [this] { m_actions.ConnectNetworkDrive(); }, Never});
    // The shortcuts refer to the selection at the time when they are pressed.
    for (const TargetCommand& command : m_targetCommands)
    {
        m_commands.push_back(
            {command.id, command.name, command.shortcut,
             [this, can = command.canExecute] { return (m_actions.*can)(m_files->Target()); },
             [this, execute = command.execute] { (m_actions.*execute)(m_files->Target()); }, Never, true});
    }
}

slipway::Command CommandRegistry::ForTarget(slipway::CommandName id, ActionTarget target) const
{
    const auto found = std::ranges::find(m_targetCommands, id, &TargetCommand::id);
    FAIL_FAST_IF(found == m_targetCommands.end());
    slipway::Command command = Find(id);
    command.canExecute = [this, can = found->canExecute, target] { return (m_actions.*can)(target); };
    command.execute = [this, execute = found->execute, target] { (m_actions.*execute)(target); };
    return command;
}

std::vector<std::vector<slipway::Command>> CommandRegistry::ForPlaces() const
{
    const auto commandsFor = [this](std::vector<TargetActions::Place> places) {
        std::vector<slipway::Command> commands;
        for (TargetActions::Place& place : places)
        {
            commands.push_back({.name = std::move(place.name),
                                .canExecute = Always,
                                .execute = [this, path = std::move(place.path)] { m_folder->GoTo(path); },
                                .isChecked = Never,
                                .image = place.icon});
        }
        return commands;
    };
    return {{Find(CommandId::ThisPc)},
            commandsFor(m_actions.UserFolders()),
            commandsFor(m_actions.Drives()),
            {Find(CommandId::OpenRecycleBin)}};
}

slipway::Command CommandRegistry::ForNewFile(slipway::NewFileType type) const
{
    const std::wstring name = type.name;
    return {.name = name,
            .canExecute = [files = m_files] { return files->CanCreate(); },
            .execute = [files = m_files, type = std::move(type)] { files->CreateFile(type); },
            .isChecked = Never};
}

slipway::Command CommandRegistry::ForProgram(ProgramChoice program, ActionTarget target) const
{
    return {.name = program.name,
            .canExecute = Always,
            .execute = [this, id = program.id,
                        target = std::move(target)] { m_actions.OpenWithProgram(target, id); },
            .isChecked = Never,
            .image = program.icon ? slipway::CreateBitmap(*program.icon) : nullptr};
}

slipway::Command CommandRegistry::ForTerminal(Terminal terminal, bool asAdministrator,
                                              ActionTarget target) const
{
    const Texts& texts = CurrentTexts();
    const std::wstring name = terminal == Terminal::CommandPrompt ? texts.commandPrompt()
                              : terminal == Terminal::PowerShell  ? L"PowerShell"
                                                                  : L"Windows Terminal";
    return {.name = asAdministrator ? texts.asAdministrator(name) : name,
            .canExecute = Always,
            .execute =
                [this, terminal, asAdministrator, target = std::move(target)] {
                    m_actions.OpenThisTerminal(target, terminal, asAdministrator);
                },
            .isChecked = Never,
            .icon = asAdministrator ? Icon::Administrator : Icon::Terminal};
}

slipway::Command CommandRegistry::ForForeignEntry(const ForeignEntry& entry) const
{
    return {.name = entry.text,
            .canExecute = [isEnabled = entry.isEnabled] { return isEnabled; },
            .execute = [this, command = entry.command] { m_actions.RunForeignEntry(command); },
            .isChecked = [isChecked = entry.isChecked] { return isChecked; },
            .icon = MissingIconOf(entry),
            .image = entry.icon ? slipway::CreateBitmap(*entry.icon) : nullptr};
}

const TargetActions& CommandRegistry::Actions() const noexcept
{
    return m_actions;
}

} // namespace skerry
