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
    {WindowPart::DrivesInThisPc, nullptr, &Texts::drivesInThisPc, true, &Settings::showsDrivesInThisPc},
    {WindowPart::Drives, L"drives", &Texts::drives, true},
    {WindowPart::NetworkDrives, nullptr, &Texts::networkDrives, true, &Settings::showsNetworkDrives},
    {WindowPart::CloudFolders, nullptr, &Texts::cloudFolders, true, &Settings::showsCloudFolders},
};

const WindowParts::Description& Describe(WindowPart part)
{
    const auto found = std::ranges::find(Parts, part, &WindowParts::Description::part);
    FAIL_FAST_IF(found == std::end(Parts));
    return *found;
}

} // namespace

WindowParts::WindowParts(UserSettings& settings)
    : m_settings{settings}, m_hidden{settings, &Settings::hiddenParts}
{
}

std::span<const WindowParts::Description> WindowParts::All() noexcept
{
    return Parts;
}

bool WindowParts::IsVisible(WindowPart part) const
{
    const Description& description = Describe(part);
    return description.isWanted ? m_settings.Current().*description.isWanted
                                : !m_hidden.Contains(description.id);
}

void WindowParts::Show(WindowPart part, bool isVisible)
{
    if (IsVisible(part) == isVisible)
    {
        return;
    }
    if (const Description& description = Describe(part); description.isWanted)
    {
        m_settings.Change([&](Settings& settings) { settings.*description.isWanted = isVisible; });
    }
    else
    {
        m_hidden.Hide(description.id, !isVisible);
    }
    m_changed();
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
