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
    ViewButton,
    QuickAccess,
    ThisPc,
    DrivesInThisPc,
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

    struct Description
    {
        WindowPart part;
        // In the settings file, for the parts that are visible until the user hides them.
        const wchar_t* id;
        Phrase<> Texts::* text;
        bool isInSidebar;
        // For the parts that are hidden until the user wants to see them, instead of the id.
        bool Settings::* isWanted{};
    };
    [[nodiscard]] static std::span<const Description> All() noexcept;

    [[nodiscard]] bool IsVisible(WindowPart part) const;
    void Show(WindowPart part, bool isVisible);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    UserSettings& m_settings;
    HiddenEntries m_hidden;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
