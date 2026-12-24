#include "KnownFolders.h"

#include <Windows.h>
#include <ShlObj.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

#include "Domain/FolderPath.h"
#include "Platform/ProgramLayout.h"

namespace skerry
{

namespace
{

std::filesystem::path KnownFolder(REFKNOWNFOLDERID id)
{
    wil::unique_cotaskmem_string path;
    // Without a check whether it exists: the user may have deleted it, or it lies on a slow network drive.
    THROW_IF_FAILED(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &path));
    return path.get();
}

constexpr std::pair<const KNOWNFOLDERID*, SpecialFolder> FoldersOfComputer[]{
    {&FOLDERID_Desktop, SpecialFolder::Desktop},     {&FOLDERID_Documents, SpecialFolder::Documents},
    {&FOLDERID_Downloads, SpecialFolder::Downloads}, {&FOLDERID_Music, SpecialFolder::Music},
    {&FOLDERID_Pictures, SpecialFolder::Pictures},   {&FOLDERID_Videos, SpecialFolder::Videos},
};

} // namespace

std::filesystem::path LogDirectory()
{
    return KnownFolder(FOLDERID_LocalAppData) / L"Skerry" / L"logs";
}

std::filesystem::path UpdateDirectory()
{
    return KnownFolder(FOLDERID_LocalAppData) / L"Skerry" / L"updates";
}

std::filesystem::path UnpackedProgramDirectory()
{
    return KnownFolder(FOLDERID_LocalAppData) / L"Skerry" / L"program";
}

std::filesystem::path IconDirectory()
{
    return KnownFolder(FOLDERID_LocalAppData) / L"Skerry" / L"icons";
}

std::filesystem::path SettingsFile()
{
    return KnownFolder(FOLDERID_RoamingAppData) / L"Skerry" / L"settings.json";
}

std::filesystem::path UserDirectory()
{
    return KnownFolder(FOLDERID_Profile);
}

std::filesystem::path ProgramDirectory()
{
    return std::filesystem::path{wil::GetModuleFileNameW<std::wstring>()}.parent_path();
}

std::filesystem::path StartedProgram()
{
    const std::filesystem::path folder = ProgramDirectory();
    const std::filesystem::path launcher = folder.parent_path() / ProgramName;
    return folder.filename() == AppFolderName && std::filesystem::exists(launcher) ? launcher
                                                                                   : folder / ProgramName;
}

std::filesystem::path NetworkLocationsDirectory()
{
    return KnownFolder(FOLDERID_NetHood);
}

std::filesystem::path RecentDirectory()
{
    return KnownFolder(FOLDERID_Recent);
}

std::vector<std::filesystem::path> DesktopDirectories()
{
    return {KnownFolder(FOLDERID_Desktop), KnownFolder(FOLDERID_PublicDesktop)};
}

std::optional<SpecialFolder> IdentifySpecialFolder(std::wstring_view path)
{
    if (IsSamePath(path, UserDirectory().wstring()))
    {
        return SpecialFolder::Home;
    }
    for (const auto& [folder, known] : ComputerFolders())
    {
        if (IsSamePath(path, known.wstring()))
        {
            return folder;
        }
    }
    return std::nullopt;
}

std::vector<std::pair<SpecialFolder, std::filesystem::path>> ComputerFolders()
{
    std::vector<std::pair<SpecialFolder, std::filesystem::path>> folders;
    for (const auto& [id, folder] : FoldersOfComputer)
    {
        folders.emplace_back(folder, KnownFolder(*id));
    }
    return folders;
}

} // namespace skerry
