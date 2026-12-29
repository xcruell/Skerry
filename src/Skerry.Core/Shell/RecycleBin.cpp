#include "Shell/RecycleBin.h"

#include <algorithm>

#include <Windows.h>
#include <ShlObj.h>
#include <propkey.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

namespace
{

// The columns of the recycle bin. No header of Windows names them.
constexpr GUID RecycleBinColumns{
    0x9B174B33, 0x40FF, 0x11D2, {0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71}};
constexpr PROPERTYKEY DeletedFrom{RecycleBinColumns, 2};
constexpr PROPERTYKEY DateDeleted{RecycleBinColumns, 3};

// With the ending that the display name lacks if the user has hidden the endings in Windows.
std::wstring FullName(std::wstring name, const std::wstring& path, bool isFolder)
{
    const std::wstring stored = slipway::NameIn(path);
    const size_t dot = stored.rfind(L'.');
    if (isFolder || dot == std::wstring::npos)
    {
        return name;
    }
    const std::wstring extension = stored.substr(dot);
    const bool isComplete =
        name.size() >= extension.size() &&
        slipway::IsSamePath(std::wstring_view{name}.substr(name.size() - extension.size()), extension);
    return isComplete ? name : name + extension;
}

RecycledItem Describe(IShellItem2* item)
{
    wil::unique_cotaskmem_string path;
    wil::unique_cotaskmem_string name;
    wil::unique_cotaskmem_string folder;
    THROW_IF_FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path));
    THROW_IF_FAILED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &name));
    THROW_IF_FAILED(item->GetString(DeletedFrom, &folder));
    FILETIME deleted{};
    THROW_IF_FAILED(item->GetFileTime(DateDeleted, &deleted));
    // Missing while Windows has not measured a folder.
    ULONGLONG size = 0;
    LOG_IF_FAILED(item->GetUInt64(PKEY_Size, &size));
    // S_FALSE if one of the two is missing.
    SFGAOF attributes{};
    THROW_IF_FAILED(item->GetAttributes(SFGAO_FOLDER | SFGAO_STREAM, &attributes));
    // An archive is both.
    const bool isFolder = (attributes & (SFGAO_FOLDER | SFGAO_STREAM)) == SFGAO_FOLDER;
    return {.path = path.get(),
            // The bin shows where the entry was, not only its name.
            .name = FullName(slipway::NameIn(name.get()), path.get(), isFolder),
            .folder = folder.get(),
            .isFolder = isFolder,
            .size = size,
            .deleted = (static_cast<uint64_t>(deleted.dwHighDateTime) << 32) | deleted.dwLowDateTime};
}

} // namespace

slipway::Result<std::vector<RecycledItem>> ReadRecycleBin()
{
    wil::com_ptr<IShellItem> bin;
    wil::com_ptr<IEnumShellItems> entries;
    THROW_IF_FAILED(
        SHGetKnownFolderItem(FOLDERID_RecycleBinFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&bin)));
    if (const HRESULT result = bin->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&entries));
        FAILED(result))
    {
        return slipway::FileError::FromHresult(result, {});
    }
    std::vector<RecycledItem> items;
    wil::com_ptr<IShellItem> entry;
    while (entries && entries->Next(1, &entry, nullptr) == S_OK)
    {
        items.push_back(Describe(entry.query<IShellItem2>().get()));
    }
    std::ranges::stable_sort(items, std::greater{}, &RecycledItem::deleted);
    return items;
}

std::vector<std::wstring> FilesOf(const std::vector<RecycledItem>& items)
{
    std::vector<std::wstring> files;
    for (const RecycledItem& item : items)
    {
        files.push_back(item.path);
        // $Rabc.txt belongs to $Iabc.txt.
        std::wstring information = item.path;
        const size_t name = information.rfind(L'\\') + 1;
        if (information.compare(name, 2, L"$R") == 0)
        {
            information[name + 1] = L'I';
            if (GetFileAttributesW(slipway::ToExtendedPath(information).c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                files.push_back(std::move(information));
            }
        }
    }
    return files;
}

} // namespace skerry
