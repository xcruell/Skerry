#include "HubSources.h"

#include <algorithm>
#include <array>
#include <functional>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <ShlObj.h>
#include <shlwapi.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Slipway.Core/Domain/FileName.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/Platform/KnownFolders.h"

namespace skerry
{

namespace
{

HubItem ItemFor(const std::wstring& path, bool isFolder)
{
    std::wstring name = slipway::NameIn(path);
    if (!isFolder)
    {
        name.resize(slipway::LengthWithoutExtension(name, false));
    }
    return {
        .kind = isFolder ? HubItemKind::Folder : HubItemKind::File, .name = std::move(name), .target = path};
}

slipway::Result<std::vector<slipway::FileItem>> ReadVisible(const std::filesystem::path& folder)
{
    const auto path = slipway::FolderPath::Parse(folder.wstring());
    if (!path.HasValue())
    {
        return path.Error();
    }
    // Empty only after a stop request.
    auto files = slipway::DirectoryReader{}.Read(path.Value(), {}).value();
    if (!files.HasValue())
    {
        return files.Error();
    }
    auto visible = std::move(files).Value();
    std::erase_if(visible, [](const slipway::FileItem& file) { return file.isHidden; });
    return visible;
}

// Empty if the shortcut is damaged or leads to something without a path.
std::optional<HubItem> ReadShortcut(IShellLinkW& link, const std::wstring& path)
{
    std::array<wchar_t, 32'768> target{};
    WIN32_FIND_DATAW data{};
    // Only reads the shortcut. The target is not searched, because it may lie on an unreachable drive.
    if (FAILED(wil::com_query<IPersistFile>(&link)->Load(path.c_str(), STGM_READ)) ||
        link.GetPath(target.data(), static_cast<int>(target.size()), &data, SLGP_RAWPATH) != S_OK ||
        PathIsRelativeW(target.data()))
    {
        return std::nullopt;
    }
    const std::wstring_view root = slipway::RootOf(target.data());
    if (GetDriveTypeW(std::wstring{root}.c_str()) == DRIVE_FIXED && !PathFileExistsW(target.data()))
    {
        return std::nullopt;
    }
    HubItem item = ItemFor(target.data(), WI_IsFlagSet(data.dwFileAttributes, FILE_ATTRIBUTE_DIRECTORY));
    item.name = slipway::NameIn(target.data());
    return item;
}

} // namespace

HubItem DescribeTarget(const std::wstring& path)
{
    // If the target is missing, it becomes a file. Opening it then shows the reason.
    const DWORD attributes = GetFileAttributesW(slipway::ToExtendedPath(path).c_str());
    return ItemFor(path, slipway::IsServer(path) || (attributes != INVALID_FILE_ATTRIBUTES &&
                                                     WI_IsFlagSet(attributes, FILE_ATTRIBUTE_DIRECTORY)));
}

slipway::Result<std::vector<HubItem>> ReadDesktop()
{
    std::vector<HubItem> items;
    for (const std::filesystem::path& folder : slipway::DesktopDirectories())
    {
        const auto files = ReadVisible(folder);
        if (!files.HasValue())
        {
            return files.Error();
        }
        for (const slipway::FileItem& file : files.Value())
        {
            items.push_back(ItemFor((folder / file.name).wstring(), file.isFolder));
        }
    }
    std::ranges::sort(items, [](const HubItem& left, const HubItem& right) {
        return StrCmpLogicalW(left.name.c_str(), right.name.c_str()) < 0;
    });
    return items;
}

slipway::Result<std::vector<HubItem>> ReadRecent(const std::filesystem::path& shortcuts, size_t most)
{
    const auto files = ReadVisible(shortcuts);
    if (!files.HasValue())
    {
        return files.Error();
    }
    std::vector<slipway::FileItem> newestFirst = files.Value();
    std::ranges::sort(newestFirst, std::ranges::greater{}, &slipway::FileItem::modified);
    const auto link = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink);
    std::vector<HubItem> items;
    for (const slipway::FileItem& file : newestFirst)
    {
        if (items.size() == most)
        {
            break;
        }
        auto item = file.isFolder ? std::nullopt : ReadShortcut(*link, (shortcuts / file.name).wstring());
        if (item && std::ranges::none_of(items, [&](const HubItem& known) {
                return slipway::IsSamePath(known.target, item->target);
            }))
        {
            items.push_back(std::move(*item));
        }
    }
    return items;
}

} // namespace skerry
