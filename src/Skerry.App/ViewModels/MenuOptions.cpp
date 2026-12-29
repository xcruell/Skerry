#include "pch.h"
#include "ViewModels/MenuOptions.h"

#include "Language/Texts.h"

namespace skerry
{

namespace
{

// In the usual order.
constexpr MenuOptions::Description Entries[]{
    {MenuEntry::New, L"new", 0, &Texts::newEntry},
    {MenuEntry::Paste, L"paste", 0, &Texts::paste},
    {MenuEntry::Undo, L"undo", 0, &Texts::undo},
    {MenuEntry::View, L"view", 1, &Texts::view},
    {MenuEntry::Sort, L"sort", 1, &Texts::sort},
    {MenuEntry::Refresh, L"refresh", 1, &Texts::refresh},
    {MenuEntry::Open, L"open", 2, &Texts::open},
    {MenuEntry::ShowInFolder, L"showInFolder", 2, &Texts::showInFolder},
    {MenuEntry::Preview, L"preview", 2, &Texts::preview},
    {MenuEntry::OpenInNewTab, L"openInNewTab", 2, &Texts::openInNewTab},
    {MenuEntry::OpenBeside, L"openBeside", 2, &Texts::openBeside},
    {MenuEntry::OpenWith, L"openWith", 2, &Texts::openWith},
    {MenuEntry::OpenInCalloo, L"openInCalloo", 2, &Texts::openInCalloo},
    {MenuEntry::OpenInMirrie, L"openInMirrie", 2, &Texts::openInMirrie},
    {MenuEntry::EditInTystie, L"editInTystie", 2, &Texts::editInTystie},
    {MenuEntry::RunAsAdministrator, L"runAsAdministrator", 2, &Texts::runAsAdministrator},
    {MenuEntry::ShowTarget, L"showTarget", 2, &Texts::openTargetLocation},
    {MenuEntry::OpenTerminal, L"openTerminal", 2, &Texts::openTerminal},
    {MenuEntry::Eject, L"eject", 2, &Texts::eject},
    {MenuEntry::DisconnectDrive, L"disconnectDrive", 2, &Texts::disconnectDrive},
    {MenuEntry::Cut, L"cut", 3, &Texts::cut, true},
    {MenuEntry::Copy, L"copy", 3, &Texts::copy, true},
    {MenuEntry::Rename, L"rename", 3, &Texts::rename, true},
    {MenuEntry::Delete, L"delete", 3, &Texts::recycle, true},
    {MenuEntry::BulkRename, L"bulkRename", 4, &Texts::bulkRename},
    {MenuEntry::PackAsZip, L"packAsZip", 4, &Texts::packAsZip},
    {MenuEntry::Unpack, L"unpack", 4, &Texts::unpack},
    {MenuEntry::Pin, L"pin", 4, &Texts::pinAndUnpin},
    {MenuEntry::AddToHub, L"addToHub", 4, &Texts::addToHub},
    {MenuEntry::ChangeLook, L"changeLook", 4, &Texts::changeLook},
    {MenuEntry::CreateLink, L"createLink", 4, &Texts::createLink},
    {MenuEntry::CopyPath, L"copyPath", 4, &Texts::copyPath},
    {MenuEntry::StorageUse, L"storageUse", 4, &Texts::storageUse},
    {MenuEntry::FindDuplicates, L"findDuplicates", 4, &Texts::findDuplicates},
    {MenuEntry::CompareFolders, L"compareFolders", 4, &Texts::compareFolders},
    {MenuEntry::Properties, L"properties", 4, &Texts::properties},
};
constexpr const wchar_t* ForeignEntries = L"foreignEntries";
constexpr const wchar_t* QuickEntriesRow = L"quickActions";

bool IsHiddenAtFirst(std::wstring_view id)
{
    const auto found = std::ranges::find(Entries, id, &MenuOptions::Description::id);
    return found != std::end(Entries) && found->isHiddenAtFirst;
}

} // namespace

MenuOptions::MenuOptions(UserSettings& settings)
    : m_settings{settings}, m_hidden{settings, &Settings::hiddenMenuEntries},
      m_shown{settings, &Settings::shownMenuEntries}
{
}

const MenuOptions::Description& MenuOptions::Describe(MenuEntry entry)
{
    const auto found = std::ranges::find(Entries, entry, &Description::entry);
    FAIL_FAST_IF(found == std::end(Entries));
    return *found;
}

std::wstring MenuOptions::IdOf(const ForeignEntry& entry)
{
    // Keeps them apart from the own ones.
    return L"foreign:" + skerry::IdOf(entry);
}

std::vector<MenuOptions::Listed> MenuOptions::All() const
{
    std::vector<Listed> all;
    for (const Description& own : Entries)
    {
        all.push_back({own.id, (CurrentTexts().*own.text)(), &own, {}});
    }
    for (const KnownMenuEntry& foreign : m_settings.Current().foreignMenuEntries)
    {
        all.push_back({foreign.id, foreign.name, nullptr, foreign.targets});
    }
    return all;
}

std::vector<KnownMenuItem> MenuOptions::Known() const
{
    std::vector<KnownMenuItem> known;
    std::ranges::transform(All(), std::back_inserter(known), [](const Listed& entry) {
        return KnownMenuItem{entry.id, entry.own ? std::optional{entry.own->group} : std::nullopt};
    });
    return known;
}

std::vector<MenuItem> MenuOptions::Layout() const
{
    const Settings& settings = m_settings.Current();
    return LayOutMenu(settings.menuOrder, settings.placesMenuSeparators, Known());
}

void MenuOptions::Arrange(const std::vector<MenuItem>& items)
{
    m_settings.Change([&](Settings& settings) {
        settings.menuOrder = ToOrder(items);
        settings.placesMenuSeparators = true;
    });
}

void MenuOptions::ResetOrder()
{
    m_settings.Change([](Settings& settings) {
        settings.menuOrder.clear();
        settings.menuGroups.clear();
        settings.placesMenuSeparators = false;
    });
}

void MenuOptions::AddSeparator()
{
    std::vector<MenuItem> items = Layout();
    items.insert(items.begin(), {MenuItemKind::Separator, {}});
    Arrange(items);
}

void MenuOptions::AddGroup(std::wstring name)
{
    const auto& groups = m_settings.Current().menuGroups;
    int number = 1;
    while (std::ranges::find(groups, std::to_wstring(number), &MenuGroup::id) != groups.end())
    {
        ++number;
    }
    const std::wstring id = std::to_wstring(number);
    std::vector<MenuItem> items = WithoutGroup(Layout(), id);
    items.insert(items.begin(), {{MenuItemKind::GroupStart, id}, {MenuItemKind::GroupEnd, id}});
    m_settings.Change([&](Settings& settings) { settings.menuGroups.push_back({id, std::move(name)}); });
    Arrange(items);
}

std::wstring MenuOptions::GroupName(const std::wstring& id) const
{
    const auto& groups = m_settings.Current().menuGroups;
    const auto found = std::ranges::find(groups, id, &MenuGroup::id);
    // Somebody has edited the file.
    return found == groups.end() || found->name.empty() ? CurrentTexts().menuGroup() : found->name;
}

void MenuOptions::RenameGroup(const std::wstring& id, std::wstring name)
{
    m_settings.Change([&](Settings& settings) {
        std::erase_if(settings.menuGroups, [&id](const MenuGroup& group) { return group.id == id; });
        settings.menuGroups.push_back({id, std::move(name)});
    });
}

void MenuOptions::RemoveGroup(const std::wstring& id)
{
    Arrange(WithoutGroup(Layout(), id));
    m_settings.Change([&id](Settings& settings) {
        std::erase_if(settings.menuGroups, [&id](const MenuGroup& group) { return group.id == id; });
    });
}

void MenuOptions::Remember(const std::vector<ForeignEntry>& entries, const std::wstring& target)
{
    auto known = m_settings.Current().foreignMenuEntries;
    for (const ForeignEntry& entry : entries)
    {
        if (entry.isSeparator)
        {
            continue;
        }
        const std::wstring id = IdOf(entry);
        auto found = std::ranges::find(known, id, &KnownMenuEntry::id);
        if (found == known.end())
        {
            found = known.insert(known.end(), {.id = id});
        }
        // May change with the language of the program.
        found->name = GeneralNameOf(entry);
        if (std::ranges::find(found->targets, target) == found->targets.end())
        {
            found->targets.push_back(target);
        }
    }
    if (known != m_settings.Current().foreignMenuEntries)
    {
        m_settings.Change([&](Settings& settings) { settings.foreignMenuEntries = std::move(known); },
                          slipway::SaveTime::Later);
    }
}

bool MenuOptions::ShowsForeignEntries() const
{
    return IsVisible(ForeignEntries);
}

void MenuOptions::ShowForeignEntries(bool isVisible)
{
    Show(ForeignEntries, isVisible);
}

bool MenuOptions::IsVisible(std::wstring_view id) const
{
    return IsHiddenAtFirst(id) ? m_shown.Contains(id) : !m_hidden.Contains(id);
}

void MenuOptions::Show(std::wstring_view id, bool isVisible)
{
    if (IsHiddenAtFirst(id))
    {
        m_shown.Set(id, isVisible);
        return;
    }
    m_hidden.Set(id, !isVisible);
}

void MenuOptions::ShowAll(bool areForeign, bool areVisible)
{
    std::vector<std::wstring> usual;
    std::vector<std::wstring> hiddenAtFirst;
    for (Listed& entry : All())
    {
        if ((entry.own == nullptr) == areForeign)
        {
            (IsHiddenAtFirst(entry.id) ? hiddenAtFirst : usual).push_back(std::move(entry.id));
        }
    }
    m_hidden.SetAll(usual, !areVisible);
    m_shown.SetAll(hiddenAtFirst, areVisible);
}

const std::vector<MenuEntry>& MenuOptions::QuickCandidates()
{
    // Whatever is a single command. Submenus have no place in a row of icons.
    static const std::vector<MenuEntry> candidates{
        MenuEntry::Cut,      MenuEntry::Copy,         MenuEntry::Rename,     MenuEntry::Delete,
        MenuEntry::Open,     MenuEntry::OpenInNewTab, MenuEntry::OpenBeside, MenuEntry::ShowInFolder,
        MenuEntry::Preview,  MenuEntry::EditInTystie, MenuEntry::PackAsZip,  MenuEntry::Unpack,
        MenuEntry::Pin,      MenuEntry::AddToHub,     MenuEntry::ChangeLook, MenuEntry::CreateLink,
        MenuEntry::CopyPath, MenuEntry::StorageUse,   MenuEntry::Properties};
    return candidates;
}

std::vector<MenuEntry> MenuOptions::QuickEntries() const
{
    std::vector<MenuEntry> entries;
    for (const std::wstring& id : m_settings.Current().quickMenuEntries)
    {
        const auto found = std::ranges::find_if(QuickCandidates(),
                                                [&id](MenuEntry entry) { return Describe(entry).id == id; });
        if (found != QuickCandidates().end())
        {
            entries.push_back(*found);
        }
    }
    return entries;
}

void MenuOptions::QuickEntries(const std::vector<MenuEntry>& entries)
{
    m_settings.Change([&entries](Settings& settings) {
        settings.quickMenuEntries.clear();
        for (const MenuEntry entry : entries)
        {
            settings.quickMenuEntries.push_back(Describe(entry).id);
        }
    });
}

bool MenuOptions::ShowsQuickEntries() const
{
    return IsVisible(QuickEntriesRow);
}

void MenuOptions::ShowQuickEntries(bool areVisible)
{
    Show(QuickEntriesRow, areVisible);
}

const std::vector<MenuOptions::Preset>& MenuOptions::Presets()
{
    static const std::vector<Preset> presets{
        {&Texts::presetMinimal,
         {MenuEntry::New, MenuEntry::Paste, MenuEntry::Undo, MenuEntry::View, MenuEntry::Sort,
          MenuEntry::Open, MenuEntry::OpenWith, MenuEntry::Properties},
         false},
        {&Texts::presetEveryday,
         {MenuEntry::New,          MenuEntry::Paste,        MenuEntry::Undo,
          MenuEntry::View,         MenuEntry::Sort,         MenuEntry::Refresh,
          MenuEntry::Open,         MenuEntry::ShowInFolder, MenuEntry::Preview,
          MenuEntry::OpenInNewTab, MenuEntry::OpenWith,     MenuEntry::OpenInCalloo,
          MenuEntry::OpenInMirrie, MenuEntry::EditInTystie, MenuEntry::RunAsAdministrator,
          MenuEntry::ShowTarget,   MenuEntry::PackAsZip,    MenuEntry::Unpack,
          MenuEntry::Pin,          MenuEntry::CopyPath,     MenuEntry::Properties},
         std::nullopt},
        {&Texts::presetEverything, {}, true},
    };
    return presets;
}

void MenuOptions::Apply(const Preset& preset)
{
    std::vector<std::wstring> visible;
    std::vector<std::wstring> hidden;
    std::vector<std::wstring> hiddenAtFirst;
    for (const Description& own : Entries)
    {
        const bool isWanted =
            preset.entries.empty() || std::ranges::find(preset.entries, own.entry) != preset.entries.end();
        (own.isHiddenAtFirst ? hiddenAtFirst : isWanted ? visible : hidden).push_back(own.id);
    }
    m_hidden.SetAll(visible, false);
    m_hidden.SetAll(hidden, true);
    m_shown.SetAll(hiddenAtFirst, false);
    if (preset.showsForeign)
    {
        ShowAll(true, *preset.showsForeign);
        ShowForeignEntries(*preset.showsForeign || ShowsForeignEntries());
    }
}

} // namespace skerry
