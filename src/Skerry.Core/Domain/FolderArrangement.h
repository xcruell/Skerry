#pragma once

#include "Domain/SortOrder.h"

namespace skerry
{

enum class ViewMode
{
    Tiles,
    // Only small icons and names, in several columns.
    List,
    // One line for every entry, with date, type and size.
    Details,
};

// How the entries of a folder are shown.
struct FolderArrangement
{
    ViewMode mode{ViewMode::Tiles};
    SortOrder order;

    [[nodiscard]] bool operator==(const FolderArrangement&) const = default;
};

} // namespace skerry
