#pragma once

#include "Language/Texts.h"
#include "ViewModels/HiddenEntries.h"

namespace skerry
{

// Parts of the window that the user can hide. The button for the settings is always there.
enum class WindowPart
{
    LogoAndName,
    HubButton,
    BulkRenameButton,
    ViewButton,
    QuickAccess,
    ThisPc,
    DrivesInThisPc,
    // How full the drives in "This PC" are.
    DriveUsage,
    Drives,
    NetworkDrives,
    CloudFolders,
};

// Which parts of the window are visible. Remembers it in the settings. Use it only on the UI thread.
class WindowParts
{
public:
    using ChangedHandler = winrt::delegate<>;

    explicit WindowParts(UserSettings& settings);
    WindowParts(const WindowParts&) = delete;
    WindowParts& operator=(const WindowParts&) = delete;

    enum class Place
    {
        Header,
        SidebarSection,
        // Belongs to a section, or to several.
        SidebarOption,
    };
    struct Description
    {
        WindowPart part;
        // In the settings file, for sections and for parts that are visible until the user hides them.
        const wchar_t* id;
        slipway::Phrase<> Texts::* text;
        Place place;
        // For the parts that are hidden until the user wants to see them, without using the id.
        bool Settings::* isWanted{};
    };
    [[nodiscard]] static std::span<const Description> All() noexcept;
    [[nodiscard]] static const Description& Describe(WindowPart part);

    [[nodiscard]] bool IsVisible(WindowPart part) const;
    void Show(WindowPart part, bool isVisible);

    // The sections of the sidebar from top to bottom, including hidden ones.
    [[nodiscard]] std::vector<WindowPart> Sections() const;
    void ArrangeSections(const std::vector<WindowPart>& sections);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    UserSettings& m_settings;
    HiddenEntries m_hidden;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
