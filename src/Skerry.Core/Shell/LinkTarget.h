#pragma once

#include <string>

#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// The full path of the file or folder that a shortcut (.lnk) leads to. Fails if it does not exist, or if the
// shortcut leads to something else, such as an app from the store. Call only on a thread with COM.
[[nodiscard]] slipway::Result<std::wstring> FindLinkTarget(const std::wstring& link);

} // namespace skerry
