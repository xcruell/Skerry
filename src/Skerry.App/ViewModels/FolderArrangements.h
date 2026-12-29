#pragma once

#include "Composition/UserSettings.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

// View and sort order of every folder, and whether hidden files appear. Remembers in the settings what the
// user has changed, the arrangements for each folder on its own or for all together. Use it only on the UI
// thread.
class FolderArrangements
{
public:
    using ChangedHandler = winrt::delegate<>;

    explicit FolderArrangements(UserSettings& settings);
    FolderArrangements(const FolderArrangements&) = delete;
    FolderArrangements& operator=(const FolderArrangements&) = delete;

    [[nodiscard]] FolderArrangement Of(const slipway::FolderPath& folder) const;
    void Change(const slipway::FolderPath& folder, const FolderArrangement& arrangement);
    void FollowRename(const std::wstring& oldPath, const std::wstring& newPath);

    // Whether a change applies only to the folder where it was made. The arrangements of single folders
    // survive while this is switched off.
    [[nodiscard]] bool AreRemembered() const noexcept;
    void AreRemembered(bool areRemembered);

    [[nodiscard]] bool ShowsHiddenFiles() const noexcept;
    void ShowsHiddenFiles(bool areShown);

    // Forgets the arrangements of single folders.
    void UseForAll(const FolderArrangement& arrangement);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    UserSettings& m_settings;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
