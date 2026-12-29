#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

struct RecycledItem
{
    // Where it lies now. Windows has given it another name there.
    std::wstring path;
    // What it was called, and in which folder.
    std::wstring name;
    std::wstring folder;
    bool isFolder{};
    // Also for folders.
    uint64_t size{};
    // FILETIME: 100 ns steps since 1601, UTC.
    uint64_t deleted{};

    [[nodiscard]] bool operator==(const RecycledItem&) const = default;
};

// What the user has deleted, from all drives, the latest first. Blocks, and belongs on a shell thread.
[[nodiscard]] slipway::Result<std::vector<RecycledItem>> ReadRecycleBin();

// What has to go so that nothing is left of these items: also the files in which Windows remembers where they
// came from.
[[nodiscard]] std::vector<std::wstring> FilesOf(const std::vector<RecycledItem>& items);

} // namespace skerry
