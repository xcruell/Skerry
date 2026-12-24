#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace skerry
{

// Draws the icon of a folder with a color and a symbol of the user. folder is the SVG file of the usual icon,
// symbol that of another icon, or empty. The result is an SVG file as well.
[[nodiscard]] std::string DrawFolder(std::string folder, std::optional<uint32_t> color,
                                     std::string_view symbol);

} // namespace skerry
