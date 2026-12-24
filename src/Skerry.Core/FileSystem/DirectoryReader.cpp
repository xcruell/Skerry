#include "DirectoryReader.h"

#include <string_view>

#include <Windows.h>
#include <wil/resource.h>

namespace skerry
{

bool HasLocalContent(uint32_t attributes) noexcept
{
    constexpr DWORD NotLocal =
        FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    return WI_AreAllFlagsClear(attributes, NotLocal);
}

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
        .isContentLocal = HasLocalContent(data.dwFileAttributes),
        // Windows reports the kind of a reparse point in this field.
        .isLink = WI_IsFlagSet(data.dwFileAttributes, FILE_ATTRIBUTE_REPARSE_POINT) &&
                  IsReparseTagNameSurrogate(data.dwReserved0),
        .size = isFolder ? 0 : Combine(data.nFileSizeHigh, data.nFileSizeLow),
        .modified = Combine(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime),
    };
}

} // namespace

std::optional<Result<std::vector<FileItem>>> DirectoryReader::Read(const FolderPath& folder,
                                                                   std::stop_token stop) const
{
    if (stop.stop_requested())
    {
        return std::nullopt;
    }
    const std::wstring pattern = ToExtendedPath(folder.PathOf(L"*"));

    WIN32_FIND_DATAW data{};
    const wil::unique_hfind search{FindFirstFileExW(
        pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH)};
    if (!search)
    {
        const DWORD error = GetLastError();
        // Only an empty drive reports this. Every other folder contains at least "." and "..".
        if (error == ERROR_FILE_NOT_FOUND && !folder.Parent())
        {
            return std::vector<FileItem>{};
        }
        return FileError::FromWin32(error, folder.Text());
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
        return FileError::FromWin32(error, folder.Text());
    }
    return items;
}

} // namespace skerry
