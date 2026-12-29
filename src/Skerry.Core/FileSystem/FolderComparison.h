#pragma once

#include <functional>
#include <stop_token>

#include "Slipway.Core/FileSystem/DirectoryReader.h"

namespace skerry
{

enum class Difference
{
    OnlyLeft,
    OnlyRight,
    LeftNewer,
    RightNewer,
    // Written at the same time but with another content, or a file on one side and a folder on the other.
    Different,
};

struct ComparedEntry
{
    // Relative to both folders. Whatever is in a folder that only one side has is not listed itself.
    std::wstring path;
    Difference difference{};
    std::optional<slipway::FileItem> left;
    std::optional<slipway::FileItem> right;
};

struct FolderDifferences
{
    // Ordered by their paths.
    std::vector<ComparedEntry> entries;
    size_t sameFiles{};
    // Folders that could not be read, and files whose content nobody could compare.
    size_t skipped{};
};

// Compares two folders with everything below them. Files with the same size and time count as the same, those
// with another time are read. Does not follow links, and leaves out what Windows protects. Blocks: never call
// it on the UI thread. progress gets the number of entries so far. Returns nothing if the caller requested to
// stop.
[[nodiscard]] std::optional<slipway::Result<FolderDifferences>> CompareFolders(
    const slipway::FolderPath& left, const slipway::FolderPath& right, bool includesHidden,
    const std::stop_token& stop, const std::function<void(size_t entries)>& progress);

} // namespace skerry
