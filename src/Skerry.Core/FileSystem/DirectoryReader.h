#pragma once

#include <optional>
#include <stop_token>
#include <vector>

#include "Domain/FileItem.h"
#include "Domain/FolderPath.h"

namespace skerry
{

// Whether a file with these Windows attributes can be read without downloading it from the cloud.
[[nodiscard]] bool HasLocalContent(uint32_t attributes) noexcept;

// Reads the entries of a folder, unsorted and including hidden ones. Those of a server are its shares.
class DirectoryReader
{
public:
    // Blocks, for unreachable network drives even for many seconds. Never call it on the UI thread.
    // Returns nothing if the caller requested to stop.
    [[nodiscard]] std::optional<Result<std::vector<FileItem>>> Read(const FolderPath& folder,
                                                                    std::stop_token stop) const;
};

} // namespace skerry
