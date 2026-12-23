#include "KnownFolders.h"

#include <Windows.h>
#include <ShlObj.h>
#include <wil/resource.h>
#include <wil/result.h>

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

std::filesystem::path UserDirectory()
{
    return KnownFolder(FOLDERID_Profile);
}

} // namespace skerry
