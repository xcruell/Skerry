#include "pch.h"
#include "ViewModels/MenuOptions.h"

#include "Domain/SectionOrder.h"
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
    {MenuEntry::EditInTystie, L"editInTystie", 2, &Texts::editInTystie},
    {MenuEntry::RunAsAdministrator, L"runAsAdministrator", 2, &Texts::runAsAdministrator},
    {MenuEntry::ShowTarget, L"showTarget", 2, &Texts::openTargetLocation},
    {MenuEntry::OpenTerminal, L"openTerminal", 2, &Texts::openTerminal},
    {MenuEntry::BulkRename, L"bulkRename", 3, &Texts::bulkRename},
    {MenuEntry::PackAsZip, L"packAsZip", 3, &Texts::packAsZip},
    {MenuEntry::Unpack, L"unpack", 3, &Texts::unpack},
    {MenuEntry::Pin, L"pin", 3, &Texts::pinAndUnpin},
    {MenuEntry::AddToHub, L"addToHub", 3, &Texts::addToHub},
    {MenuEntry::ChangeLook, L"changeLook", 3, &Texts::changeLook},
    {MenuEntry::CreateLink, L"createLink", 3, &Texts::createLink},
    {MenuEntry::CopyPath, L"copyPath", 3, &Texts::copyPath},
    {MenuEntry::Properties, L"properties", 3, &Texts::properties},
};
constexpr const wchar_t* ForeignEntries = L"foreignEntries";

} // namespace

MenuOptions::MenuOptions(UserSettings& settings)
    : m_settings{settings}, m_hidden{settings, &Settings::hiddenMenuEntries}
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
    std::map<std::wstring, Listed> entries;
    std::vector<std::wstring> known;
    const auto add = [&](Listed entry) {
        known.push_back(entry.id);
        entries.emplace(entry.id, std::move(entry));
    };
    for (const Description& own : Entries)
    {
        add({own.id, (CurrentTexts().*own.text)(), &own, {}});
    }
    for (const KnownMenuEntry& foreign : m_settings.Current().foreignMenuEntries)
    {
        add({foreign.id, foreign.name, nullptr, foreign.targets});
    }
    std::vector<Listed> all;
    for (const std::wstring& id : MergeOrder(m_settings.Current().menuOrder, known))
    {
        all.push_back(entries.at(id));
    }
    return all;
}

void MenuOptions::Arrange(std::vector<std::wstring> ids)
{
    m_settings.Change([&](Settings& settings) { settings.menuOrder = std::move(ids); });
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
    return !m_hidden.Contains(id);
}

void MenuOptions::Show(std::wstring_view id, bool isVisible)
{
    m_hidden.Hide(id, !isVisible);
}

void MenuOptions::ShowAll(bool areVisible)
{
    std::vector<std::wstring> ids;
    std::ranges::transform(All(), std::back_inserter(ids), &Listed::id);
    m_hidden.HideAll(ids, !areVisible);
}

} // namespace skerry
