#pragma once

#include <filesystem>
#include <vector>

#include "Domain/HubItem.h"
#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// A tile for a program, file or folder. Blocks, for unreachable network drives even for many seconds.
[[nodiscard]] HubItem DescribeTarget(const std::wstring& path);

// Everything that lies on the desktop of the current user and of all users, except for hidden files. Blocks.
[[nodiscard]] slipway::Result<std::vector<HubItem>> ReadDesktop();

// The files and folders that Windows remembers as recently used, newest first. Leaves out those on this
// computer that no longer exist. Blocks. Needs COM on the calling thread.
[[nodiscard]] slipway::Result<std::vector<HubItem>> ReadRecent(const std::filesystem::path& shortcuts,
                                                               size_t most);

} // namespace skerry
