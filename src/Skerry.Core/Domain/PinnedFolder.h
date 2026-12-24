#pragma once

#include <string>

namespace skerry
{

// A folder in the quick access.
struct PinnedFolder
{
    std::wstring name;
    std::wstring path;

    [[nodiscard]] bool operator==(const PinnedFolder&) const = default;
};

} // namespace skerry
