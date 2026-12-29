#pragma once

#include "Composition/UserSettings.h"

namespace skerry
{

// What the user can make larger and smaller.
enum class SizeKind
{
    // Longer side of a preview in the tiles, in device-independent pixels.
    Tiles,
    // Icon and text in the list and the details, 1 is normal.
    Rows,
    // What a row is higher than its icon, in device-independent pixels.
    RowSpacing,
    // Icons and tiles in the sidebar, 1 is normal.
    Sidebar,
    // Follows Sidebar until the user separates them.
    SidebarText,
    // The space inside of an entry, 1 is normal.
    SidebarPadding,
    // Between two entries, and of the whole sidebar, in device-independent pixels.
    SidebarSpacing,
    SidebarWidth,
    // The cells of the hub, 1 is normal.
    Hub,
};

// Which size belongs to the entries of a folder.
[[nodiscard]] SizeKind EntrySizeIn(ViewMode mode) noexcept;

struct SizeLimits
{
    double minimum;
    double standard;
    double maximum;
};

// The sizes of everything that can be scaled, and how the entries of a folder are set apart. Remembers them
// in the settings. Use it only on the UI thread.
class ViewOptions
{
public:
    using ChangedHandler = winrt::delegate<>;

    explicit ViewOptions(UserSettings& settings);
    ViewOptions(const ViewOptions&) = delete;
    ViewOptions& operator=(const ViewOptions&) = delete;

    [[nodiscard]] const SizeLimits& Limits(SizeKind kind) const;
    [[nodiscard]] double Size(SizeKind kind) const;
    // Sizes outside of the limits are adjusted to them.
    void Size(SizeKind kind, double size);
    // One step, for example of the mouse wheel.
    void Enlarge(SizeKind kind);
    void Shrink(SizeKind kind);
    void ResetSize(SizeKind kind);

    [[nodiscard]] bool IsSidebarTextCoupled() const noexcept;
    void IsSidebarTextCoupled(bool isCoupled);

    // For the list and the details.
    [[nodiscard]] bool TintsColumns() const noexcept;
    void TintsColumns(bool areTinted);
    [[nodiscard]] bool ShowsEntryLines() const noexcept;
    void ShowsEntryLines(bool areShown);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    struct SizeOption
    {
        std::optional<double> Settings::* setting;
        SizeLimits limits;
    };

    [[nodiscard]] double StandardSize(SizeKind kind) const;
    void Turn(bool Settings::* option, bool isOn);

    UserSettings& m_settings;
    std::map<SizeKind, SizeOption> m_sizes;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
