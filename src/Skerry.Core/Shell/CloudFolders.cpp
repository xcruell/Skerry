#include "CloudFolders.h"

#include <algorithm>
#include <optional>

#include <sddl.h>
#include <ShlObj_core.h>
#include <Shlwapi.h>
#include <wil/registry.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/token_helpers.h>

#include "Domain/FolderPath.h"
#include "FileSystem/DriveReader.h"

namespace skerry
{

namespace
{

bool IsMissing(LSTATUS status)
{
    return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
}

// Empty if it is missing or no text. Other programs write these values, and may do so in an unexpected way.
std::wstring ReadText(HKEY hive, const std::wstring& key, const wchar_t* name)
{
    DWORD size = 0;
    LSTATUS status = RegGetValueW(hive, key.c_str(), name, RRF_RT_REG_SZ, nullptr, nullptr, &size);
    std::wstring text(size / sizeof(wchar_t), L'\0');
    if (status == ERROR_SUCCESS)
    {
        status = RegGetValueW(hive, key.c_str(), name, RRF_RT_REG_SZ, nullptr, text.data(), &size);
    }
    if (IsMissing(status) || status == ERROR_UNSUPPORTED_TYPE)
    {
        return {};
    }
    THROW_IF_WIN32_ERROR(status);
    text.resize(wcsnlen(text.c_str(), text.size()));
    return text;
}

std::vector<std::wstring> KeysIn(HKEY hive, const std::wstring& key)
{
    wil::unique_hkey handle;
    const LSTATUS status = RegOpenKeyExW(hive, key.c_str(), 0, KEY_READ, &handle);
    if (IsMissing(status))
    {
        return {};
    }
    THROW_IF_WIN32_ERROR(status);
    std::vector<std::wstring> names;
    for (const auto& entry : wil::make_range(wil::reg::key_iterator{handle.get()}, wil::reg::key_iterator{}))
    {
        names.emplace_back(entry.name);
    }
    return names;
}

// OneDrive registers the id of a folder instead of its path.
std::wstring PathOfKnownFolder(const std::wstring& id)
{
    GUID folder{};
    wil::unique_cotaskmem_string path;
    if (FAILED(CLSIDFromString(id.c_str(), &folder)) ||
        FAILED(SHGetKnownFolderPath(folder, KF_FLAG_DONT_VERIFY, nullptr, &path)))
    {
        return {};
    }
    return path.get();
}

// Some names lie in a program file, such as "C:\Program.exe,-101".
std::wstring ResolveName(const std::wstring& name)
{
    if (name.find(L",-") == std::wstring::npos)
    {
        return name;
    }
    wchar_t text[256]{};
    const std::wstring reference = name.starts_with(L'@') ? name : L'@' + name;
    return SUCCEEDED(SHLoadIndirectString(reference.c_str(), text, ARRAYSIZE(text), nullptr))
               ? text
               : std::wstring{};
}

std::wstring CurrentUser()
{
    const auto user = wil::get_token_information<TOKEN_USER>();
    wil::unique_hlocal_string id;
    THROW_IF_WIN32_BOOL_FALSE(ConvertSidToStringSidW(user->User.Sid, &id));
    return id.get();
}

// Leaves out what does not exist, for example after a program was removed, and what is there already.
void Add(std::vector<PinnedFolder>& folders, std::wstring name, const std::wstring& path)
{
    const auto folder = FolderPath::Parse(path);
    if (!folder.HasValue() || !PathIsDirectoryW(folder.Value().Text().c_str()) ||
        std::ranges::any_of(folders, [&](const PinnedFolder& known) {
            return IsSamePath(known.path, folder.Value().Text());
        }))
    {
        return;
    }
    if (name.empty())
    {
        name = folder.Value().Name();
    }
    folders.push_back({std::move(name), folder.Value().Text()});
}

} // namespace

std::vector<PinnedFolder> ReadCloudRegistrations(const CloudRegistrations& places)
{
    std::vector<PinnedFolder> folders;
    for (const std::wstring& id : KeysIn(HKEY_CURRENT_USER, places.explorerEntries))
    {
        const std::wstring key = places.classes + L'\\' + id;
        const std::wstring target = key + L"\\Instance\\InitPropertyBag";
        std::wstring path = ReadText(HKEY_CURRENT_USER, target, L"TargetFolderPath");
        if (path.empty())
        {
            path = PathOfKnownFolder(ReadText(HKEY_CURRENT_USER, target, L"TargetKnownFolder"));
        }
        Add(folders, ResolveName(ReadText(HKEY_CURRENT_USER, key, nullptr)), path);
    }
    const std::wstring user = CurrentUser();
    for (const std::wstring& id : KeysIn(places.syncRootsHive, places.syncRoots))
    {
        const std::wstring key = places.syncRoots + L'\\' + id;
        Add(folders, ResolveName(ReadText(places.syncRootsHive, key, L"DisplayNameResource")),
            ReadText(places.syncRootsHive, key + L"\\UserSyncRoots", user.c_str()));
    }
    return folders;
}

std::vector<PinnedFolder> FindCloudFolders()
{
    constexpr const wchar_t* GoogleDrive = L"Google Drive";
    auto folders = ReadCloudRegistrations({});
    for (const Drive& drive : ListDrives().drives)
    {
        if (drive.kind != DriveKind::Local)
        {
            continue;
        }
        // A drive that cannot be read, such as an empty card reader, has no name.
        const auto space = ReadDriveSpace(drive);
        if (space.HasValue() && space.Value().label == GoogleDrive)
        {
            Add(folders, GoogleDrive, drive.root);
        }
    }
    return folders;
}

} // namespace skerry
