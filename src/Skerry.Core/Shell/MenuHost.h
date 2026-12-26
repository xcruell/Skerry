#pragma once

#include <Windows.h>

namespace skerry
{

// The other side of ForeignMenu, running in Skerry.MenuHost.exe. Reads menus until Skerry closes the pipe, or
// until it has run one entry. Returns the exit code: the result of that entry.
[[nodiscard]] HRESULT RunMenuHost(HANDLE requests, HANDLE replies);

} // namespace skerry
