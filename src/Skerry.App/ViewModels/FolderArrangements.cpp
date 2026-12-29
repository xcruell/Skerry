#include "pch.h"
#include "ViewModels/FolderArrangements.h"

namespace skerry
{

FolderArrangements::FolderArrangements(UserSettings& settings) : m_settings{settings} {}

FolderArrangement FolderArrangements::Of(const slipway::FolderPath& folder) const
{
    const Settings& settings = m_settings.Current();
    const auto own = settings.remembersArrangements ? settings.folderArrangements.find(folder.Text())
                                                    : settings.folderArrangements.end();
    return own != settings.folderArrangements.end() ? own->second : settings.arrangement;
}

void FolderArrangements::Change(const slipway::FolderPath& folder, const FolderArrangement& arrangement)
{
    if (arrangement == Of(folder))
    {
        return;
    }
    m_settings.Change([&](Settings& settings) {
        if (!settings.remembersArrangements)
        {
            settings.arrangement = arrangement;
        }
        else if (arrangement == settings.arrangement)
        {
            settings.folderArrangements.erase(folder.Text());
        }
        else
        {
            settings.folderArrangements.insert_or_assign(folder.Text(), arrangement);
        }
    });
    m_changed();
}

void FolderArrangements::FollowRename(const std::wstring& oldPath, const std::wstring& newPath)
{
    auto arrangements = m_settings.Current().folderArrangements;
    if (skerry::FollowRename(arrangements, oldPath, newPath))
    {
        m_settings.Change([&](Settings& settings) { settings.folderArrangements = std::move(arrangements); });
        m_changed();
    }
}

bool FolderArrangements::AreRemembered() const noexcept
{
    return m_settings.Current().remembersArrangements;
}

void FolderArrangements::AreRemembered(bool areRemembered)
{
    m_settings.Change([&](Settings& settings) { settings.remembersArrangements = areRemembered; });
    m_changed();
}

bool FolderArrangements::ShowsHiddenFiles() const noexcept
{
    return m_settings.Current().showsHiddenFiles;
}

void FolderArrangements::ShowsHiddenFiles(bool areShown)
{
    m_settings.Change([&](Settings& settings) { settings.showsHiddenFiles = areShown; });
    m_changed();
}

void FolderArrangements::UseForAll(const FolderArrangement& arrangement)
{
    m_settings.Change([&](Settings& settings) {
        settings.arrangement = arrangement;
        settings.folderArrangements.clear();
    });
    m_changed();
}

winrt::event_token FolderArrangements::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void FolderArrangements::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
