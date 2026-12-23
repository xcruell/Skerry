#include "pch.h"
#include "ViewModels/CommandRegistry.h"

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

} // namespace

CommandRegistry::CommandRegistry(winrt::com_ptr<FolderViewModel> folder) : m_folder{std::move(folder)}
{
    AddNavigation();
    AddSorting();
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
    const Command& command = Find(id);
    if (command.canExecute())
    {
        command.execute();
    }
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

} // namespace skerry
