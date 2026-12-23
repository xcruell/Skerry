#pragma once

#include <string>
#include <vector>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <wil/com.h>

#include "Domain/Result.h"

namespace skerry
{

// Paths as the objects that the Windows shell works with. Call only on a thread with COM.
[[nodiscard]] Result<wil::com_ptr<IShellItem>> FindShellItem(const std::wstring& path);
// Fails for the first path that does not exist. All paths must lie in the same folder.
[[nodiscard]] Result<wil::com_ptr<IShellItemArray>> CreateShellItemArray(
    const std::vector<std::wstring>& paths);

// The format in which all programs exchange files. The paths must exist and lie in the same folder.
[[nodiscard]] Result<wil::com_ptr<IDataObject>> CreateFileDataObject(const std::vector<std::wstring>& paths);

} // namespace skerry
