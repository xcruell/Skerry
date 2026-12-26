#pragma once

#include <string>
#include <vector>

#include <Windows.h>

#include "Domain/PinnedFolder.h"

namespace skerry
{

// Where programs such as Nextcloud and OneDrive tell Windows about their folders.
struct CloudRegistrations
{
    // Below HKEY_CURRENT_USER: the entries they add to the Windows Explorer, and what those entries are.
    std::wstring explorerEntries{
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Desktop\\NameSpace"};
    std::wstring classes{L"Software\\Classes\\CLSID"};
    // The folders whose files Windows downloads when they are opened, for all users.
    HKEY syncRootsHive{HKEY_LOCAL_MACHINE};
    std::wstring syncRoots{L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SyncRootManager"};
};

// The registered folders of the current user that exist. Reads neither their content nor the network.
[[nodiscard]] std::vector<PinnedFolder> ReadCloudRegistrations(const CloudRegistrations& places);

// These folders, and the drive that Google Drive creates instead of registering a folder. May wait for a
// sleeping drive, so never call it on the UI thread.
[[nodiscard]] std::vector<PinnedFolder> FindCloudFolders();

} // namespace skerry
