#include "pch.h"
#include "ViewModels/ViewOptions.h"

#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

namespace
{

// The same factor in both directions, so that one step back leads to the size before.
constexpr double Step = 1.15;

SizeLimits ReadLimits(const wchar_t* minimum, const wchar_t* standard, const wchar_t* maximum)
{
    return {slipway::ThemeResource<double>(minimum), slipway::ThemeResource<double>(standard),
            slipway::ThemeResource<double>(maximum)};
}

} // namespace

ViewOptions::ViewOptions(UserSettings& settings)
    : m_settings{settings},
      m_sizes{
          {SizeKind::Tiles,
           {&Settings::tileSize,
            ReadLimits(L"TilePreviewMinSize", L"TilePreviewSize", L"TilePreviewMaxSize")}},
          {SizeKind::Rows, {&Settings::rowScale, ReadLimits(L"RowMinScale", L"RowScale", L"RowMaxScale")}},
          {SizeKind::RowSpacing,
           {&Settings::rowSpacing, ReadLimits(L"RowMinSpacing", L"RowSpacing", L"RowMaxSpacing")}},
          {SizeKind::Sidebar,
           {&Settings::sidebarScale, ReadLimits(L"SidebarMinScale", L"SidebarScale", L"SidebarMaxScale")}},
          {SizeKind::SidebarText,
           {&Settings::sidebarTextScale,
            ReadLimits(L"SidebarTextMinScale", L"SidebarScale", L"SidebarTextMaxScale")}},
          {SizeKind::SidebarPadding,
           {&Settings::sidebarPadding,
            ReadLimits(L"SidebarMinPaddingScale", L"SidebarPaddingScale", L"SidebarMaxPaddingScale")}},
          {SizeKind::SidebarSpacing,
           {&Settings::sidebarSpacing,
            ReadLimits(L"SidebarMinSpacing", L"SidebarSpacing", L"SidebarMaxSpacing")}},
          {SizeKind::SidebarWidth,
           {&Settings::sidebarWidth, ReadLimits(L"SidebarMinWidth", L"SidebarWidth", L"SidebarMaxWidth")}},
          {SizeKind::Hub, {&Settings::hubScale, ReadLimits(L"HubMinScale", L"HubScale", L"HubMaxScale")}},
      }
{
}

const SizeLimits& ViewOptions::Limits(SizeKind kind) const
{
    return m_sizes.at(kind).limits;
}

double ViewOptions::Size(SizeKind kind) const
{
    const auto& [setting, limits] = m_sizes.at(kind);
    // The file may contain any number.
    return std::clamp((m_settings.Current().*setting).value_or(StandardSize(kind)), limits.minimum,
                      limits.maximum);
}

void ViewOptions::Size(SizeKind kind, double size)
{
    // Converting to percent and back is not exact, and must not count as a change.
    constexpr double Tolerance = 1e-6;
    const auto& [setting, limits] = m_sizes.at(kind);
    const double adjusted = std::clamp(size, limits.minimum, limits.maximum);
    if (std::abs(adjusted - Size(kind)) > Tolerance)
    {
        m_settings.Change([adjusted, member = setting](Settings& settings) { settings.*member = adjusted; });
        m_changed();
    }
}

void ViewOptions::Enlarge(SizeKind kind)
{
    Size(kind, Size(kind) * Step);
}

void ViewOptions::Shrink(SizeKind kind)
{
    Size(kind, Size(kind) / Step);
}

void ViewOptions::ResetSize(SizeKind kind)
{
    const auto setting = m_sizes.at(kind).setting;
    if (m_settings.Current().*setting)
    {
        m_settings.Change([setting](Settings& settings) { (settings.*setting).reset(); });
        m_changed();
    }
}

double ViewOptions::StandardSize(SizeKind kind) const
{
    // Small text is hard to read, so it changes only half as much as the icons.
    constexpr double Share = 0.5;
    const double standard = Limits(kind).standard;
    return kind == SizeKind::SidebarText ? standard + Share * (Size(SizeKind::Sidebar) - standard) : standard;
}

bool ViewOptions::IsSidebarTextCoupled() const noexcept
{
    return !m_settings.Current().sidebarTextScale;
}

void ViewOptions::IsSidebarTextCoupled(bool isCoupled)
{
    if (isCoupled)
    {
        ResetSize(SizeKind::SidebarText);
    }
    else if (IsSidebarTextCoupled())
    {
        const double size = Size(SizeKind::SidebarText);
        m_settings.Change([size](Settings& settings) { settings.sidebarTextScale = size; });
        m_changed();
    }
}

bool ViewOptions::TintsColumns() const noexcept
{
    return m_settings.Current().tintsColumns;
}

void ViewOptions::TintsColumns(bool areTinted)
{
    Turn(&Settings::tintsColumns, areTinted);
}

bool ViewOptions::ShowsEntryLines() const noexcept
{
    return m_settings.Current().showsEntryLines;
}

void ViewOptions::ShowsEntryLines(bool areShown)
{
    Turn(&Settings::showsEntryLines, areShown);
}

void ViewOptions::Turn(bool Settings::* option, bool isOn)
{
    if (m_settings.Current().*option != isOn)
    {
        m_settings.Change([option, isOn](Settings& settings) { settings.*option = isOn; });
        m_changed();
    }
}

SizeKind EntrySizeIn(ViewMode mode) noexcept
{
    return mode == ViewMode::Tiles ? SizeKind::Tiles : SizeKind::Rows;
}

winrt::event_token ViewOptions::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void ViewOptions::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
