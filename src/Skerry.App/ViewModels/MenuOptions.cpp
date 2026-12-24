#include "pch.h"
#include "ViewModels/MenuOptions.h"

#include "Language/Language.h"

namespace skerry
{

namespace
{

constexpr MenuOptions::Description Entries[]{
    {MenuEntry::OpenInNewTab, L"openInNewTab", &Texts::openInNewTab},
    {MenuEntry::OpenWith, L"openWith", &Texts::openWith},
    {MenuEntry::Pin, L"pin", &Texts::pinAndUnpin},
    {MenuEntry::CopyPath, L"copyPath", &Texts::copyPath},
    {MenuEntry::Properties, L"properties", &Texts::properties},
    {MenuEntry::Undo, L"undo", &Texts::undo},
    {MenuEntry::View, L"view", &Texts::view},
    {MenuEntry::Sort, L"sort", &Texts::sort},
    {MenuEntry::Refresh, L"refresh", &Texts::refresh},
};

const wchar_t* IdOf(MenuEntry entry)
{
    const auto found = std::ranges::find(Entries, entry, &MenuOptions::Description::entry);
    FAIL_FAST_IF(found == std::end(Entries));
    return found->id;
}

} // namespace

const wchar_t* MenuOptions::Description::Name() const
{
    return (CurrentTexts().*text)();
}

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
