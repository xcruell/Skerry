#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace skerry
{

// What the user has chosen for the icon of a folder.
struct FolderLook
{
    // 0xRRGGBB. Empty: the usual color.
    std::optional<uint32_t> color;
    // The id of a symbol that lies on the folder. Empty: none.
    std::wstring symbol;
    // The name of an image in the IconStore, which replaces the whole icon. Empty: none.
    std::wstring image;

    [[nodiscard]] bool operator==(const FolderLook&) const = default;
};

} // namespace skerry
