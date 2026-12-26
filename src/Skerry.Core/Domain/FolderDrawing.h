#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace skerry
{

// Draws the icon of a folder with a color and a symbol of the user. folder is the SVG file of the usual icon,
// symbol that of another icon, or empty. With a plate, a white circle lies behind the symbol. The result is
// an SVG file as well.
[[nodiscard]] std::string DrawFolder(std::string folder, std::optional<uint32_t> color,
                                     std::string_view symbol, bool hasPlate = true);

} // namespace skerry
