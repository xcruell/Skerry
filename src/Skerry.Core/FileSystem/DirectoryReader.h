#pragma once

#include <optional>
#include <stop_token>
#include <vector>

#include "Domain/FileItem.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

// Reads the entries of a folder, unsorted and including hidden ones. Those of a server are its shares.
class DirectoryReader
{
public:
    // Blocks, for unreachable network drives even for many seconds. Never call it on the UI thread.
    // Returns nothing if the caller requested to stop.
    [[nodiscard]] std::optional<slipway::Result<std::vector<FileItem>>> Read(
        const slipway::FolderPath& folder, std::stop_token stop) const;
    // One file or folder. Not for drives and shares, which are no entries of a folder.
    [[nodiscard]] slipway::Result<FileItem> ReadEntry(const std::wstring& path) const;
};

} // namespace skerry
