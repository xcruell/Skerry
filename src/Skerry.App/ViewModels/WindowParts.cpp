#include "pch.h"
#include "ViewModels/WindowParts.h"

namespace skerry
{

namespace
{

constexpr WindowParts::Description Parts[]{
    {WindowPart::LogoAndName, L"logoAndName", &Texts::logoAndName, false},
    {WindowPart::HubButton, L"hubButton", &Texts::hubButton, false},
    {WindowPart::ViewButton, L"viewButton", &Texts::viewButton, false},
    {WindowPart::QuickAccess, L"quickAccess", &Texts::quickAccess, true},
    {WindowPart::ThisPc, L"thisPc", &Texts::thisPc, true},
    {WindowPart::Drives, L"drives", &Texts::drives, true},
};

const wchar_t* IdOf(WindowPart part)
{
    const auto found = std::ranges::find(Parts, part, &WindowParts::Description::part);
    FAIL_FAST_IF(found == std::end(Parts));
    return found->id;
}

} // namespace

WindowParts::WindowParts(UserSettings& settings) : m_hidden{settings, &Settings::hiddenParts} {}

std::span<const WindowParts::Description> WindowParts::All() noexcept
{
    return Parts;
}

bool WindowParts::IsVisible(WindowPart part) const
{
    return !m_hidden.Contains(IdOf(part));
}

void WindowParts::Show(WindowPart part, bool isVisible)
{
    if (m_hidden.Hide(IdOf(part), !isVisible))
    {
        m_changed();
    }
}

winrt::event_token WindowParts::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void WindowParts::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
