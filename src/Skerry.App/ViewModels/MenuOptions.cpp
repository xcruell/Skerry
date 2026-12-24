#include "pch.h"
#include "ViewModels/MenuOptions.h"

#include "Language/Language.h"

namespace skerry
{

namespace
{

constexpr MenuOptions::Description Entries[]{
    {MenuEntry::Preview, L"preview", &Texts::preview},
    {MenuEntry::OpenInNewTab, L"openInNewTab", &Texts::openInNewTab},
    {MenuEntry::OpenBeside, L"openBeside", &Texts::openBeside},
    {MenuEntry::OpenWith, L"openWith", &Texts::openWith},
    {MenuEntry::Pin, L"pin", &Texts::pinAndUnpin},
    {MenuEntry::AddToHub, L"addToHub", &Texts::addToHub},
    {MenuEntry::ChangeLook, L"changeLook", &Texts::changeLook},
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

MenuOptions::MenuOptions(UserSettings& settings) : m_hidden{settings, &Settings::hiddenMenuEntries} {}

std::span<const MenuOptions::Description> MenuOptions::All() noexcept
{
    return Entries;
}

bool MenuOptions::IsVisible(MenuEntry entry) const
{
    return !m_hidden.Contains(IdOf(entry));
}

void MenuOptions::Show(MenuEntry entry, bool isVisible)
{
    m_hidden.Hide(IdOf(entry), !isVisible);
}

} // namespace skerry
