#include "pch.h"
#include "ViewModels/MenuOptions.h"

namespace skerry
{

namespace
{

constexpr MenuOptions::Description Entries[]{
    {MenuEntry::OpenInNewTab, L"openInNewTab", L"In neuem Tab öffnen"},
    {MenuEntry::OpenWith, L"openWith", L"Öffnen mit …"},
    {MenuEntry::Pin, L"pin", L"An Schnellzugriff anheften und lösen"},
    {MenuEntry::CopyPath, L"copyPath", L"Pfad kopieren"},
    {MenuEntry::Properties, L"properties", L"Eigenschaften"},
    {MenuEntry::Undo, L"undo", L"Rückgängig"},
    {MenuEntry::View, L"view", L"Ansicht"},
    {MenuEntry::Sort, L"sort", L"Sortieren"},
    {MenuEntry::Refresh, L"refresh", L"Aktualisieren"},
};

const wchar_t* IdOf(MenuEntry entry)
{
    const auto found = std::ranges::find(Entries, entry, &MenuOptions::Description::entry);
    FAIL_FAST_IF(found == std::end(Entries));
    return found->id;
}

} // namespace

MenuOptions::MenuOptions(UserSettings& settings) : m_settings{settings} {}

std::span<const MenuOptions::Description> MenuOptions::All() noexcept
{
    return Entries;
}

bool MenuOptions::IsVisible(MenuEntry entry) const
{
    const auto& hidden = m_settings.Current().hiddenMenuEntries;
    return std::ranges::find(hidden, IdOf(entry)) == hidden.end();
}

void MenuOptions::Show(MenuEntry entry, bool isVisible)
{
    if (isVisible != IsVisible(entry))
    {
        m_settings.Change([&](Settings& settings) {
            if (isVisible)
            {
                std::erase(settings.hiddenMenuEntries, IdOf(entry));
            }
            else
            {
                settings.hiddenMenuEntries.push_back(IdOf(entry));
            }
        });
    }
}

} // namespace skerry
