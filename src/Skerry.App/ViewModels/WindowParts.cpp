#include "pch.h"
#include "ViewModels/WindowParts.h"

#include "Domain/SectionOrder.h"

namespace skerry
{

namespace
{

using Place = WindowParts::Place;

constexpr WindowParts::Description Parts[]{
    {WindowPart::LogoAndName, L"logoAndName", &Texts::logoAndName, Place::Header},
    {WindowPart::HubButton, L"hubButton", &Texts::hubButton, Place::Header},
    {WindowPart::BulkRenameButton, L"bulkRenameButton", &Texts::bulkRenameButton, Place::Header},
    {WindowPart::ViewButton, L"viewButton", &Texts::viewButton, Place::Header},
    {WindowPart::QuickAccess, L"quickAccess", &Texts::quickAccess, Place::SidebarSection},
    {WindowPart::ThisPc, L"thisPc", &Texts::thisPc, Place::SidebarSection},
    {WindowPart::DrivesInThisPc, nullptr, &Texts::drivesInThisPc, Place::SidebarOption,
     &Settings::showsDrivesInThisPc},
    {WindowPart::DriveUsage, L"driveUsage", &Texts::hideDriveUsage, Place::SidebarOption},
    {WindowPart::Drives, L"drives", &Texts::drives, Place::SidebarSection},
    {WindowPart::NetworkDrives, nullptr, &Texts::networkDrives, Place::SidebarOption,
     &Settings::showsNetworkDrives},
    {WindowPart::CloudFolders, L"cloudFolders", &Texts::cloudFolders, Place::SidebarSection,
     &Settings::showsCloudFolders},
};

} // namespace

WindowParts::WindowParts(UserSettings& settings)
    : m_settings{settings}, m_hidden{settings, &Settings::hiddenParts}
{
}

std::span<const WindowParts::Description> WindowParts::All() noexcept
{
    return Parts;
}

const WindowParts::Description& WindowParts::Describe(WindowPart part)
{
    const auto found = std::ranges::find(Parts, part, &Description::part);
    FAIL_FAST_IF(found == std::end(Parts));
    return *found;
}

std::vector<WindowPart> WindowParts::Sections() const
{
    std::vector<std::wstring> known;
    for (const Description& part : Parts)
    {
        if (part.place == Place::SidebarSection)
        {
            known.emplace_back(part.id);
        }
    }
    std::vector<WindowPart> sections;
    for (const std::wstring& id : CompleteOrder(m_settings.Current().sidebarSections, known))
    {
        const auto isSection = [&](const Description& part) {
            return part.place == Place::SidebarSection && part.id == id;
        };
        sections.push_back(std::ranges::find_if(Parts, isSection)->part);
    }
    return sections;
}

void WindowParts::ArrangeSections(const std::vector<WindowPart>& sections)
{
    std::vector<std::wstring> ids;
    std::ranges::transform(sections, std::back_inserter(ids),
                           [](WindowPart part) { return Describe(part).id; });
    m_settings.Change([&](Settings& settings) { settings.sidebarSections = std::move(ids); });
    m_changed();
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
