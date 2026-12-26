#pragma once

#include "Composition/UserSettings.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// The colors and icons that the user has given single folders. Remembers them in the settings. Use it only on
// the UI thread.
class FolderLooks
{
public:
    using ChangedHandler = winrt::delegate<>;
    using QuestionHandler = winrt::delegate<void(std::wstring path)>;

    FolderLooks(UserSettings& settings, IconProvider& icons);
    FolderLooks(const FolderLooks&) = delete;
    FolderLooks& operator=(const FolderLooks&) = delete;

    // The usual look if the user has chosen nothing.
    [[nodiscard]] FolderLook Of(const std::wstring& path) const;
    void Change(const std::wstring& path, const FolderLook& look);
    void FollowRename(const std::wstring& oldPath, const std::wstring& newPath);

    // Null if the user has chosen nothing.
    [[nodiscard]] IconProvider::ImageSource OwnIcon(const std::wstring& path) const;
    // Also knows the folders that have an icon of their own, such as the music of the user.
    [[nodiscard]] IconProvider::ImageSource IconOf(const std::wstring& path) const;

    // Lets the user choose. The window shows the question.
    void Ask(const std::wstring& path);
    winrt::event_token Asked(QuestionHandler const& handler);
    void Asked(winrt::event_token const& token) noexcept;

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    UserSettings& m_settings;
    IconProvider& m_icons;
    winrt::event<ChangedHandler> m_changed;
    winrt::event<QuestionHandler> m_asked;
};

} // namespace skerry
