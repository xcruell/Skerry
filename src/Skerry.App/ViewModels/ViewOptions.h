#pragma once

#include "Composition/UserSettings.h"

namespace skerry
{

// How the entries of a folder are arranged. Remembers it in the settings. Use it only on the UI thread.
class ViewOptions
{
public:
    using ChangedHandler = winrt::delegate<>;

    explicit ViewOptions(UserSettings& settings);
    ViewOptions(const ViewOptions&) = delete;
    ViewOptions& operator=(const ViewOptions&) = delete;

    [[nodiscard]] ViewMode Mode() const noexcept;
    void Mode(ViewMode mode);

    // Longer side of a preview in the tiles, in device-independent pixels.
    [[nodiscard]] double TileSize() const noexcept;
    // Sizes outside of the limits are adjusted to them.
    void TileSize(double size);
    [[nodiscard]] double MinimumTileSize() const noexcept;
    [[nodiscard]] double MaximumTileSize() const noexcept;
    void ResetTileSize();

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    UserSettings& m_settings;
    double m_standardTileSize;
    double m_minimumTileSize;
    double m_maximumTileSize;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
