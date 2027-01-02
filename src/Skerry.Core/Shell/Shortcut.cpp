#include "Shell/Shortcut.h"

#include <array>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <Shlwapi.h>
#include <wil/com.h>
#include <wil/resource.h>

#include "Domain/FileTypes.h"

namespace skerry
{

std::optional<Shortcut> ReadShortcut(const std::wstring& path)
{
    if (!HasExtension(path, L".lnk"))
    {
        return std::nullopt;
    }
    const auto link = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink);
    std::array<wchar_t, 32'768> target{};
    WIN32_FIND_DATAW data{};
    if (FAILED(link.query<IPersistFile>()->Load(path.c_str(), STGM_READ)) ||
        link->GetPath(target.data(), static_cast<int>(target.size()), &data, 0) != S_OK ||
        PathIsRelativeW(target.data()))
    {
        return std::nullopt;
    }
    std::array<wchar_t, MAX_PATH> icon{};
    int index = 0;
    return Shortcut{
        .target = target.data(),
        .isFolder = WI_IsFlagSet(data.dwFileAttributes, FILE_ATTRIBUTE_DIRECTORY),
        .hasOwnIcon = link->GetIconLocation(icon.data(), static_cast<int>(icon.size()), &index) == S_OK &&
                      icon.front() != L'\0',
    };
}

} // namespace skerry
