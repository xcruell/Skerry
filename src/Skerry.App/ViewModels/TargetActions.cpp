#include "pch.h"
#include "ViewModels/TargetActions.h"

#include "Domain/DropAction.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Domain/PathMap.h"
#include "Language/Texts.h"
#include "ViewModels/ClipboardText.h"
#include "ViewModels/FolderTabs.h"

namespace skerry
{

TargetActions::TargetActions(winrt::com_ptr<FolderViewModel> folder, winrt::com_ptr<SidebarViewModel> sidebar,
                             FolderTabs& tabs, FolderLooks& looks, winrt::com_ptr<HubViewModel> hub,
                             EntryProperties& properties, FileLauncher& launcher,
                             ShellContextMenu& classicMenu, ForeignMenu& foreignMenu)
    : m_folder{std::move(folder)}, m_sidebar{std::move(sidebar)}, m_tabs{tabs}, m_looks{looks},
      m_hub{std::move(hub)}, m_properties{properties}, m_launcher{launcher}, m_classicMenu{classicMenu},
      m_foreignMenu{foreignMenu}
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
           !slipway::IsSamePath(target.paths.front(), folder) && !LiesIn(target.paths.front(), folder);
}

bool TargetActions::IsLink(const ActionTarget& target) const
{
    return target.paths.size() == 1 && !target.isFolder && HasExtension(target.paths.front(), L".lnk");
}

bool TargetActions::IsProgram(const ActionTarget& target) const
{
    constexpr const wchar_t* Extensions[]{L".exe", L".bat", L".cmd", L".msc"};
    return target.paths.size() == 1 && !target.isFolder &&
           std::ranges::any_of(Extensions, [&](const wchar_t* extension) {
               return HasExtension(target.paths.front(), extension);
           });
}

bool TargetActions::CanOpenTerminal(const ActionTarget& target) const
{
    return target.isFolder && !slipway::IsServer(target.paths.front());
}

bool TargetActions::CanOpenInNewTab(const ActionTarget& target) const
{
    return target.isFolder && !target.isBackground;
}

bool TargetActions::CanOpenWith(const ActionTarget& target) const
{
    return target.paths.size() == 1 && !target.isFolder;
}

bool TargetActions::CanOpenInCalloo(const ActionTarget& target) const
{
    return CanOpenIn(Calloo, target);
}

bool TargetActions::CanEditInTystie(const ActionTarget& target) const
{
    return CanOpenIn(Tystie, target);
}

bool TargetActions::CanOpenIn(const SiblingProgram& program, const ActionTarget& target) const
{
    return HasPaths(target) && !target.isFolder && !target.isBackground &&
           std::ranges::all_of(target.paths, program.takes) && Find(program).has_value();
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

bool TargetActions::CanShowProperties(const ActionTarget& target) const
{
    return HasOneFolder(target) || (HasPaths(target) && std::ranges::none_of(target.paths, slipway::IsRoot));
}

bool TargetActions::HasOneFolder(const ActionTarget& target) const
{
    if (!HasPaths(target))
    {
        return false;
    }
    const std::wstring& first = target.paths.front();
    const std::wstring_view folder{first.data(), first.size() - slipway::NameIn(first).size()};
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

void TargetActions::ShowTarget(const ActionTarget& target) const
{
    m_folder->ShowLinkTarget(target.paths.front());
}

void TargetActions::RunAsAdministrator(const ActionTarget& target) const
{
    const std::wstring& path = target.paths.front();
    m_launcher.RunAsAdministrator(
        path, m_folder->NoticeOnFailure(CurrentTexts().cannotOpen(slipway::NameIn(path))));
}

void TargetActions::OpenInCalloo(const ActionTarget& target) const
{
    OpenIn(Calloo, target);
}

void TargetActions::EditInTystie(const ActionTarget& target) const
{
    OpenIn(Tystie, target);
}

void TargetActions::OpenIn(const SiblingProgram& program, const ActionTarget& target) const
{
    // May be gone since the menu was opened.
    if (auto file = Find(program))
    {
        m_launcher.OpenIn(
            std::move(*file), target.paths,
            m_folder->NoticeOnFailure(CurrentTexts().cannotOpen(slipway::NameIn(target.paths.front()))));
    }
}

void TargetActions::OpenTerminal(const ActionTarget& target) const
{
    m_launcher.OpenTerminal(target.paths.front(), m_folder->NoticeOnFailure(CurrentTexts().terminalFailed()));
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
    m_launcher.OpenWith(path, m_folder->NoticeOnFailure(CurrentTexts().cannotOpen(slipway::NameIn(path))));
}

void TargetActions::OpenWithProgram(const ActionTarget& target, const std::wstring& programId) const
{
    const std::wstring& path = target.paths.front();
    m_launcher.OpenWith(path, programId,
                        m_folder->NoticeOnFailure(CurrentTexts().cannotOpen(slipway::NameIn(path))));
}

void TargetActions::FindPrograms(const ActionTarget& target, int iconSize,
                                 std::function<void(std::vector<ProgramChoice>)> found) const
{
    m_launcher.FindPrograms(target.paths.front(), iconSize, std::move(found));
}

void TargetActions::FindForeignEntries(const ActionTarget& target,
                                       std::function<void(std::vector<ForeignEntry>)> found) const
{
    const auto [x, y] = target.menuPosition.value_or(winrt::Windows::Graphics::PointInt32{});
    // Without an answer, the menu simply has no foreign entries. A missing file is reported by whatever the
    // user chooses then.
    m_foreignMenu.Read({target.paths, target.isBackground, {x, y}}, found,
                       [found](const slipway::FileError&) { found({}); });
}

void TargetActions::RunForeignEntry(uint32_t command) const
{
    m_foreignMenu.Run(command, m_folder->NoticeOnFailure(CurrentTexts().foreignEntryFailed()));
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
    CopyText(text);
}

void TargetActions::ShowProperties(const ActionTarget& target) const
{
    const auto showInWindows = [&launcher = m_launcher, paths = target.paths,
                                failed = m_folder->NoticeOnFailure(CurrentTexts().propertiesFailed())] {
        launcher.ShowProperties(paths, failed);
    };
    // Windows knows more about drives and shares, such as how full they are.
    if (std::ranges::any_of(target.paths, slipway::IsRoot))
    {
        showInWindows();
        return;
    }
    m_properties.Ask({target.paths, HasOneFolder(target) ? std::function<void()>{showInWindows} : nullptr});
}

void TargetActions::ShowClassicMenu(const ActionTarget& target) const
{
    const auto [x, y] = target.menuPosition.value();
    m_classicMenu.Show({target.paths, target.isBackground, {x, y}},
                       [reload = m_folder->ReloadAfterwards(),
                        report = m_folder->NoticeOnFailure(CurrentTexts().classicMenuFailed())](
                           slipway::Result<bool> result) {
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
