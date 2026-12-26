#include "QuickAccessService.h"

#include <utility>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <propsys.h>
#include <shlobj_core.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Slipway.Core/Shell/ShellItems.h"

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

slipway::Result<std::vector<PinnedFolder>> ReadFolders()
{
    PROPERTYKEY isPinnedKey{};
    THROW_IF_FAILED(PSGetPropertyKeyFromName(L"System.Home.IsPinned", &isPinnedKey));

    const auto quickAccess = slipway::FindShellItem(QuickAccessPath);
    if (!quickAccess.HasValue())
    {
        return quickAccess.Error();
    }
    wil::com_ptr<IEnumShellItems> entries;
    HRESULT result = quickAccess.Value()->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&entries));
    if (FAILED(result))
    {
        return slipway::FileError::FromHresult(result, QuickAccessPath);
    }

    std::vector<PinnedFolder> folders;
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
            folders.push_back({name.get(), path.get()});
        }
    }
    THROW_IF_FAILED(result);
    return folders;
}

} // namespace

QuickAccessService::QuickAccessService(slipway::ShellThread& thread) noexcept : m_thread{thread} {}

void QuickAccessService::ReadPinnedFolders(Completion completed)
{
    m_thread.Post([completed = std::move(completed)] { completed(ReadFolders()); });
}

} // namespace skerry
