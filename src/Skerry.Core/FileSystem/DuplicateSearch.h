#pragma once

#include <functional>
#include <stop_token>

#include "Slipway.Core/FileSystem/DirectoryReader.h"

namespace skerry
{

struct DuplicateGroup
{
    struct Copy
    {
        std::wstring path;
        // FILETIME in UTC.
        uint64_t modified{};
    };

    // Of each copy.
    uint64_t size{};
    // At least two, the oldest first.
    std::vector<Copy> copies;

    // What would be free if only one of them was left.
    [[nodiscard]] uint64_t Surplus() const noexcept;
};

struct DuplicateProgress
{
    size_t files{};
    // How far the contents are compared. The second one is 0 while the folders are still being read.
    uint64_t comparedBytes{};
    uint64_t bytesToCompare{};
};

struct DuplicateResult
{
    // Those with the largest surplus first.
    std::vector<DuplicateGroup> groups;
    size_t files{};
    // Folders and files that could not be read, or are in the cloud only.
    size_t skipped{};
};

// Finds files with the same content in everything below a folder. Leaves out empty files, whatever Windows
// protects, and links, because a second way to the same file takes no space. Blocks, often for minutes: never
// call it on the UI thread. progress runs on this thread, several times each second. Returns nothing if the
// caller requested to stop.
[[nodiscard]] std::optional<DuplicateResult> FindDuplicates(
    const slipway::FolderPath& folder, bool includesHidden, const std::stop_token& stop,
    const std::function<void(const DuplicateProgress& progress)>& progress);

} // namespace skerry
