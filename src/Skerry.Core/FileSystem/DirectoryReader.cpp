#include "DirectoryReader.h"
#include "Slipway.Core/Platform/LocalContent.h"

#include <span>
#include <string_view>

#include <Windows.h>

#include <lm.h>
#include <wil/resource.h>

namespace skerry
{

namespace
{

uint64_t Combine(DWORD high, DWORD low)
{
    return (static_cast<uint64_t>(high) << 32) | low;
}

FileItem ToFileItem(const WIN32_FIND_DATAW& data)
{
    const bool isFolder = WI_IsFlagSet(data.dwFileAttributes, FILE_ATTRIBUTE_DIRECTORY);
    return {
        .name = data.cFileName,
        .isFolder = isFolder,
        .isHidden = WI_IsFlagSet(data.dwFileAttributes, FILE_ATTRIBUTE_HIDDEN),
        .isContentLocal = slipway::HasLocalContent(data.dwFileAttributes),
        // Windows reports the kind of a reparse point in this field.
        .isLink = WI_IsFlagSet(data.dwFileAttributes, FILE_ATTRIBUTE_REPARSE_POINT) &&
                  IsReparseTagNameSurrogate(data.dwReserved0),
        .size = isFolder ? 0 : Combine(data.nFileSizeHigh, data.nFileSizeLow),
        .modified = Combine(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime),
    };
}

using unique_shares = wil::unique_any<SHARE_INFO_1*, decltype(&NetApiBufferFree), NetApiBufferFree>;

// For Windows, a server is no folder.
slipway::Result<std::vector<FileItem>> ReadShares(const std::wstring& server)
{
    unique_shares shares;
    DWORD count = 0;
    DWORD total = 0;
    const NET_API_STATUS status =
        NetShareEnum(const_cast<wchar_t*>(server.c_str()), 1, reinterpret_cast<BYTE**>(shares.put()),
                     MAX_PREFERRED_LENGTH, &count, &total, nullptr);
    if (status != NERR_Success)
    {
        return slipway::FileError::FromWin32(status, server);
    }
    std::vector<FileItem> items;
    for (const SHARE_INFO_1& share : std::span{shares.get(), count})
    {
        // The others are printers and connections between programs.
        if ((share.shi1_type & STYPE_MASK) == STYPE_DISKTREE)
        {
            std::wstring name = share.shi1_netname;
            const bool isHidden = name.ends_with(L'$');
            items.push_back({.name = std::move(name), .isFolder = true, .isHidden = isHidden});
        }
    }
    return items;
}

} // namespace

std::optional<slipway::Result<std::vector<FileItem>>> DirectoryReader::Read(const slipway::FolderPath& folder,
                                                                            std::stop_token stop) const
{
    if (stop.stop_requested())
    {
        return std::nullopt;
    }
    if (slipway::IsServer(folder.Text()))
    {
        return ReadShares(folder.Text());
    }
    const std::wstring pattern = slipway::ToExtendedPath(folder.PathOf(L"*"));

    WIN32_FIND_DATAW data{};
    const wil::unique_hfind search{FindFirstFileExW(
        pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH)};
    if (!search)
    {
        const DWORD error = GetLastError();
        // Only an empty drive reports this. Every other folder contains at least "." and "..".
        if (error == ERROR_FILE_NOT_FOUND && slipway::IsRoot(folder.Text()))
        {
            return std::vector<FileItem>{};
        }
        return slipway::FileError::FromWin32(error, folder.Text());
    }

    std::vector<FileItem> items;
    do
    {
        if (stop.stop_requested())
        {
            return std::nullopt;
        }
        const std::wstring_view name{data.cFileName};
        if (name != L"." && name != L"..")
        {
            items.push_back(ToFileItem(data));
        }
    } while (FindNextFileW(search.get(), &data));

    if (const DWORD error = GetLastError(); error != ERROR_NO_MORE_FILES)
    {
        // An incomplete list must not look like the content of the folder.
        return slipway::FileError::FromWin32(error, folder.Text());
    }
    return items;
}

slipway::Result<FileItem> DirectoryReader::ReadEntry(const std::wstring& path) const
{
    WIN32_FIND_DATAW data{};
    const wil::unique_hfind search{FindFirstFileExW(slipway::ToExtendedPath(path).c_str(), FindExInfoBasic,
                                                    &data, FindExSearchNameMatch, nullptr, 0)};
    if (!search)
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    return ToFileItem(data);
}

} // namespace skerry
