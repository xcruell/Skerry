#include "pch.h"
#include "ViewModels/TargetActions.h"

#include "Domain/DropAction.h"
#include "Domain/FolderPath.h"
#include "Domain/PathMap.h"
#include "Language/Language.h"
#include "ViewModels/FolderTabs.h"

namespace skerry
{

using winrt::Windows::ApplicationModel::DataTransfer::Clipboard;
using winrt::Windows::ApplicationModel::DataTransfer::DataPackage;

TargetActions::TargetActions(winrt::com_ptr<FolderViewModel> folder, winrt::com_ptr<SidebarViewModel> sidebar,
                             FolderTabs& tabs, FolderLooks& looks, winrt::com_ptr<HubViewModel> hub,
                             FileLauncher& launcher, ShellContextMenu& classicMenu)
    : m_folder{std::move(folder)}, m_sidebar{std::move(sidebar)}, m_tabs{tabs}, m_looks{looks},
      m_hub{std::move(hub)}, m_launcher{launcher}, m_classicMenu{classicMenu}
{
}

bool TargetActions::CanOpen(const ActionTarget& target) const
{
    return target.paths.size() == 1 && !target.isBackground;
}

bool TargetActions::CanShowInFolder(const ActionTarget& target) const
{
    const std::wstring& folder = m_folder->Folder().Text();
    return target.paths.size() == 1 && !target.isBackground && IsInside(target.paths.front(), folder) &&
           !IsSamePath(target.paths.front(), folder) && !LiesIn(target.paths.front(), folder);
}

bool TargetActions::CanOpenInNewTab(const ActionTarget& target) const
{
    return target.isFolder && !target.isBackground;
}

bool TargetActions::CanOpenWith(const ActionTarget& target) const
{
    return target.paths.size() == 1 && !target.isFolder;
}

bool TargetActions::CanPin(const ActionTarget& target) const
{
    return target.isFolder && !m_sidebar->IsPinned(target.paths.front());
}

bool TargetActions::CanUnpin(const ActionTarget& target) const
{
    return target.isFolder && m_sidebar->IsPinned(target.paths.front());
}

bool TargetActions::CanAddToHub(const ActionTarget& target) const
{
    return !std::ranges::all_of(target.paths,
                                [&](const std::wstring& path) { return m_hub->Contains(path); });
}

bool TargetActions::CanChangeLook(const ActionTarget& target) const
{
    return target.isFolder;
}

bool TargetActions::CanShowClassicMenu(const ActionTarget& target) const
{
    return HasOneFolder(target) && target.menuPosition.has_value();
}

bool TargetActions::HasOneFolder(const ActionTarget& target) const
{
    if (!HasPaths(target))
    {
        return false;
    }
    const std::wstring& first = target.paths.front();
    const std::wstring_view folder{first.data(), first.size() - NameIn(first).size()};
    return target.paths.size() == 1 ||
           std::ranges::all_of(target.paths, [&](const std::wstring& path) { return LiesIn(path, folder); });
}

bool TargetActions::HasPaths(const ActionTarget& target) const
{
    return !target.paths.empty();
}

void TargetActions::Open(const ActionTarget& target) const
{
    if (target.isFolder)
    {
        m_folder->GoTo(target.paths.front());
    }
    else
    {
        m_folder->OpenFile(target.paths.front());
    }
}

void TargetActions::ShowInFolder(const ActionTarget& target) const
{
    m_folder->ShowInItsFolder(target.paths.front());
}

void TargetActions::OpenInNewTab(const ActionTarget& target) const
{
    m_tabs.OpenInBackground(target.paths.front());
}

void TargetActions::OpenBeside(const ActionTarget& target) const
{
    m_tabs.OpenBeside(target.paths.front());
}

void TargetActions::OpenWith(const ActionTarget& target) const
{
    const std::wstring& path = target.paths.front();
    m_launcher.OpenWith(path, m_folder->NoticeOnFailure(CurrentTexts().cannotOpen(NameIn(path))));
}

void TargetActions::Pin(const ActionTarget& target) const
{
    m_sidebar->PinFolder(target.paths.front());
}

void TargetActions::Unpin(const ActionTarget& target) const
{
    m_sidebar->UnpinFolder(target.paths.front());
}

void TargetActions::AddToHub(const ActionTarget& target) const
{
    m_hub->AddPaths(target.paths);
}

void TargetActions::ChangeLook(const ActionTarget& target) const
{
    m_looks.Ask(target.paths.front());
}

void TargetActions::CopyPath(const ActionTarget& target) const
{
    std::wstring text;
    for (const std::wstring& path : target.paths)
    {
        text += text.empty() ? path : L"\r\n" + path;
    }
    DataPackage data;
    data.SetText(text);
    Clipboard::SetContent(data);
    // Stays available after Skerry was closed.
    Clipboard::Flush();
}

void TargetActions::ShowProperties(const ActionTarget& target) const
{
    m_launcher.ShowProperties(target.paths, m_folder->NoticeOnFailure(CurrentTexts().propertiesFailed()));
}

void TargetActions::ShowClassicMenu(const ActionTarget& target) const
{
    const auto [x, y] = target.menuPosition.value();
    m_classicMenu.Show(
        {target.paths, target.isBackground, {x, y}},
        [reload = m_folder->ReloadAfterwards(),
         report = m_folder->NoticeOnFailure(CurrentTexts().classicMenuFailed())](Result<bool> result) {
            if (!result.HasValue())
            {
                report(result.Error());
            }
            else if (result.Value())
            {
                // Other programs may have changed files.
                reload();
            }
        });
}

} // namespace skerry
