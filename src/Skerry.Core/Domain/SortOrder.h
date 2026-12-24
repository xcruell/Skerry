#pragma once

#include <vector>

#include "Domain/FileItem.h"

namespace skerry
{

enum class SortKey
{
    Name,
    Modified,
    Type,
    Size,
};

struct SortOrder
{
    SortKey key{SortKey::Name};
    bool isDescending{};

    [[nodiscard]] bool operator==(const SortOrder&) const = default;
};

// Folders always come first. Equal entries are ordered by name, with numbers in natural order (2 before 10).
[[nodiscard]] bool ComesBefore(const FileItem& left, const FileItem& right, SortOrder order);
void Sort(std::vector<FileItem>& items, SortOrder order);

} // namespace skerry
