#include "pch.h"
#include "ViewModels/FolderLooks.h"

#include "Slipway.Core/FileSystem/DriveReader.h"
#include "Slipway/Files/SpecialFolders.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

namespace
{

slipway::IconName UsualIcon(const std::wstring& path)
{
    if (const auto special = slipway::IdentifySpecialFolder(path))
    {
        return slipway::IconOf(*special);
    }
    return !slipway::IsRoot(path)                                      ? Icon::Folder
           : slipway::KindOfDrive(path) == slipway::DriveKind::Network ? Icon::NetworkDrive
                                                                       : Icon::LocalDrive;
}

} // namespace

FolderLooks::FolderLooks(UserSettings& settings, IconProvider& icons) : m_settings{settings}, m_icons{icons}
{
}

FolderLook FolderLooks::Of(const std::wstring& path) const
{
    const auto& looks = m_settings.Current().folderLooks;
    const auto look = looks.find(path);
    return look == looks.end() ? FolderLook{} : look->second;
}

void FolderLooks::Change(const std::wstring& path, const FolderLook& look)
{
    if (look == Of(path))
    {
        return;
    }
    m_settings.Change([&](Settings& settings) {
        if (look == FolderLook{})
        {
            settings.folderLooks.erase(path);
        }
        else
        {
            settings.folderLooks.insert_or_assign(path, look);
        }
    });
    m_changed();
}

void FolderLooks::FollowRename(const std::wstring& oldPath, const std::wstring& newPath)
{
    PathMap<FolderLook> looks = m_settings.Current().folderLooks;
    if (skerry::FollowRename(looks, oldPath, newPath))
    {
        m_settings.Change([&](Settings& settings) { settings.folderLooks = std::move(looks); });
        m_changed();
    }
}

IconProvider::ImageSource FolderLooks::OwnIcon(const std::wstring& path) const
{
    const auto& looks = m_settings.Current().folderLooks;
    const auto look = looks.find(path);
    return look == looks.end() ? nullptr : m_icons.ForFolder(look->second);
}

IconProvider::ImageSource FolderLooks::IconOf(const std::wstring& path) const
{
    const auto own = OwnIcon(path);
    return own ? own : m_icons.Get(UsualIcon(path));
}

void FolderLooks::Ask(const std::wstring& path)
{
    m_asked(path);
}

winrt::event_token FolderLooks::Asked(QuestionHandler const& handler)
{
    return m_asked.add(handler);
}

void FolderLooks::Asked(winrt::event_token const& token) noexcept
{
    m_asked.remove(token);
}

winrt::event_token FolderLooks::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void FolderLooks::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
