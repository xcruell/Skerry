#include "QuickAccessService.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <propsys.h>
#include <shellapi.h>
#include <shlobj_core.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Shell/ShellItems.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* QuickAccessPath = L"shell:::{679f85cb-0220-4080-b29b-5540cc05aab6}";

// The quick access also contains recently used files and folders. Only pinned ones have this property.
bool IsPinned(IShellItem2& item, const PROPERTYKEY& isPinnedKey)
{
    BOOL isPinned = FALSE;
    const HRESULT result = item.GetBool(isPinnedKey, &isPinned);
    if (result == HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
    {
        return false;
    }
    THROW_IF_FAILED(result);
    return isPinned != FALSE;
}

struct PinnedItem
{
    PinnedFolder folder;
    wil::com_ptr<IShellItem> item;
};

bool IsSameFolder(const PinnedFolder& folder, const std::wstring& path)
{
    return CompareStringOrdinal(folder.path.c_str(), -1, path.c_str(), -1, TRUE) == CSTR_EQUAL;
}

Result<std::vector<PinnedItem>> ReadPinnedItems()
{
    PROPERTYKEY isPinnedKey{};
    THROW_IF_FAILED(PSGetPropertyKeyFromName(L"System.Home.IsPinned", &isPinnedKey));

    const auto quickAccess = FindShellItem(QuickAccessPath);
    if (!quickAccess.HasValue())
    {
        return quickAccess.Error();
    }
    wil::com_ptr<IEnumShellItems> entries;
    HRESULT result = quickAccess.Value()->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&entries));
    if (FAILED(result))
    {
        return FileError::FromHresult(result, QuickAccessPath);
    }

    std::vector<PinnedItem> folders;
    wil::com_ptr<IShellItem> entry;
    while ((result = entries->Next(1, entry.put(), nullptr)) == S_OK)
    {
        const auto item = entry.query<IShellItem2>();
        wil::unique_cotaskmem_string path;
        // Entries without a path, such as libraries, cannot be shown as a folder yet.
        if (IsPinned(*item, isPinnedKey) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        {
            wil::unique_cotaskmem_string name;
            THROW_IF_FAILED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &name));
            folders.push_back({{name.get(), path.get()}, entry});
        }
    }
    THROW_IF_FAILED(result);
    return folders;
}

std::optional<FileError> InvokeVerb(IShellItem& item, const char* verb, const std::wstring& path)
{
    wil::com_ptr<IContextMenu> menu;
    THROW_IF_FAILED(item.BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&menu)));
    const wil::unique_hmenu commands{CreatePopupMenu()};
    THROW_LAST_ERROR_IF_NULL(commands);
    // The menu knows its commands only after this.
    THROW_IF_FAILED(menu->QueryContextMenu(commands.get(), 0, 1, 0x7FFF, CMF_NORMAL));
    CMINVOKECOMMANDINFO command{
        .cbSize = sizeof(command), .fMask = CMIC_MASK_FLAG_NO_UI, .lpVerb = verb, .nShow = SW_SHOWNORMAL};
    if (const HRESULT result = menu->InvokeCommand(&command); FAILED(result))
    {
        return FileError::FromHresult(result, path);
    }
    return std::nullopt;
}

} // namespace

std::vector<PinnedFolder> Arrange(std::vector<PinnedFolder> folders, const std::vector<std::wstring>& order)
{
    const auto position = [&order](const PinnedFolder& folder) {
        return std::ranges::find_if(order, [&](const std::wstring& path) {
            return CompareStringOrdinal(path.c_str(), -1, folder.path.c_str(), -1, TRUE) == CSTR_EQUAL;
        });
    };
    std::ranges::stable_sort(folders, {}, position);
    return folders;
}

QuickAccessService::QuickAccessService(ShellThread& thread) noexcept : m_thread{thread} {}

void QuickAccessService::ReadPinnedFolders(Completion completed)
{
    m_thread.Post([completed = std::move(completed)] {
        const auto items = ReadPinnedItems();
        if (!items.HasValue())
        {
            completed(items.Error());
            return;
        }
        std::vector<PinnedFolder> folders;
        std::ranges::transform(items.Value(), std::back_inserter(folders), &PinnedItem::folder);
        completed(std::move(folders));
    });
}

void QuickAccessService::Pin(std::wstring path, ChangeCompletion completed)
{
    m_thread.Post([path = std::move(path), completed = std::move(completed)] {
        const auto items = ReadPinnedItems();
        if (!items.HasValue())
        {
            completed(items.Error());
            return;
        }
        // For a pinned folder, the command would remove the pin.
        if (std::ranges::any_of(items.Value(),
                                [&](const PinnedItem& item) { return IsSameFolder(item.folder, path); }))
        {
            completed(std::nullopt);
            return;
        }
        const auto item = FindShellItem(path);
        completed(item.HasValue() ? InvokeVerb(*item.Value(), "pintohome", path)
                                  : std::optional{item.Error()});
    });
}

void QuickAccessService::Unpin(std::wstring path, ChangeCompletion completed)
{
    m_thread.Post([path = std::move(path), completed = std::move(completed)] {
        const auto items = ReadPinnedItems();
        if (!items.HasValue())
        {
            completed(items.Error());
            return;
        }
        // The entry of the quick access, not the folder itself, which may not exist any more.
        const auto pinned = std::ranges::find_if(
            items.Value(), [&](const PinnedItem& item) { return IsSameFolder(item.folder, path); });
        completed(pinned == items.Value().end() ? std::nullopt
                                                : InvokeVerb(*pinned->item, "unpinfromhome", path));
    });
}

} // namespace skerry
