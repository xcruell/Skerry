#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "Domain/IconOutline.h"

namespace skerry
{

// What the user has chosen for the icon of a folder.
struct FolderLook
{
    // 0xRRGGBB. Empty: the usual color.
    std::optional<uint32_t> color;
    // The id of a symbol that lies on the folder. Empty: none.
    std::wstring symbol;
    // Whether a white circle lies behind the symbol.
    bool hasPlate{true};
    // The name of an image in the IconStore, which replaces the whole icon. Empty: none.
    std::wstring image;
    // Around the image. Only counts together with one.
    std::optional<IconOutline> outline;

    [[nodiscard]] bool operator==(const FolderLook&) const = default;
};

} // namespace skerry
