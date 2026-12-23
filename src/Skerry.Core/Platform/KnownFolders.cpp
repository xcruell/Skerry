#include "KnownFolders.h"

#include <Windows.h>
#include <ShlObj.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/safecast.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

namespace skerry
{

namespace
{

std::filesystem::path KnownFolder(REFKNOWNFOLDERID id)
{
    wil::unique_cotaskmem_string path;
    THROW_IF_FAILED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &path));
    return path.get();
}

} // namespace

std::filesystem::path LogDirectory()
{
    return KnownFolder(FOLDERID_LocalAppData) / L"Skerry" / L"logs";
}

std::filesystem::path UpdateDirectory()
{
    return KnownFolder(FOLDERID_LocalAppData) / L"Skerry" / L"updates";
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

std::filesystem::path NetworkLocationsDirectory()
{
    return KnownFolder(FOLDERID_NetHood);
}

std::optional<SpecialFolder> IdentifySpecialFolder(std::wstring_view path)
{
    const std::pair<REFKNOWNFOLDERID, SpecialFolder> folders[]{
        {FOLDERID_Profile, SpecialFolder::Home},        {FOLDERID_Desktop, SpecialFolder::Desktop},
        {FOLDERID_Documents, SpecialFolder::Documents}, {FOLDERID_Downloads, SpecialFolder::Downloads},
        {FOLDERID_Music, SpecialFolder::Music},         {FOLDERID_Pictures, SpecialFolder::Pictures},
        {FOLDERID_Videos, SpecialFolder::Videos},
    };
    for (const auto& [id, folder] : folders)
    {
        const std::wstring known = KnownFolder(id).wstring();
        if (CompareStringOrdinal(path.data(), wil::safe_cast<int>(path.size()), known.c_str(),
                                 wil::safe_cast<int>(known.size()), TRUE) == CSTR_EQUAL)
        {
            return folder;
        }
    }
    return std::nullopt;
}

} // namespace skerry
