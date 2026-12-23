#include "KnownFolders.h"

#include <Windows.h>
#include <ShlObj.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

std::filesystem::path LogDirectory()
{
    wil::unique_cotaskmem_string localAppData;
    THROW_IF_FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &localAppData));
    return std::filesystem::path{localAppData.get()} / L"Skerry" / L"logs";
}

} // namespace skerry
