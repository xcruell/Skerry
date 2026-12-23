#include "pch.h"
#include "ViewModels/ViewOptions.h"

#include "Themes/ThemeResource.h"

namespace skerry
{

ViewOptions::ViewOptions(UserSettings& settings)
    : m_settings{settings}, m_standardTileSize{ThemeResource<double>(L"TilePreviewSize")},
      m_minimumTileSize{ThemeResource<double>(L"TilePreviewMinSize")},
      m_maximumTileSize{ThemeResource<double>(L"TilePreviewMaxSize")}
{
}

ViewMode ViewOptions::Mode() const noexcept
{
    return m_settings.Current().viewMode;
}

void ViewOptions::Mode(ViewMode mode)
{
    if (mode != Mode())
    {
        m_settings.Change([mode](Settings& settings) { settings.viewMode = mode; });
        m_changed();
    }
}

double ViewOptions::TileSize() const noexcept
{
    // The file may contain any number.
    return std::clamp(m_settings.Current().tileSize.value_or(m_standardTileSize), m_minimumTileSize,
                      m_maximumTileSize);
}

void ViewOptions::TileSize(double size)
{
    const double adjusted = std::clamp(size, m_minimumTileSize, m_maximumTileSize);
    if (adjusted != TileSize())
    {
        m_settings.Change([adjusted](Settings& settings) { settings.tileSize = adjusted; });
        m_changed();
    }
}

double ViewOptions::MinimumTileSize() const noexcept
{
    return m_minimumTileSize;
}

double ViewOptions::MaximumTileSize() const noexcept
{
    return m_maximumTileSize;
}

void ViewOptions::ResetTileSize()
{
    TileSize(m_standardTileSize);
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
