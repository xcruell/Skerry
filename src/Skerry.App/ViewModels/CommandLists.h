#pragma once

#include "ViewModels/CommandRegistry.h"

namespace skerry
{

// With names that also make sense without a menu around them, such as "Sort by: Name".
[[nodiscard]] std::vector<slipway::Command> WithFullNames(std::vector<slipway::Command> commands);

// What the search for commands offers. While a page covers the files, nothing that changes them.
[[nodiscard]] std::vector<slipway::Command> SearchableCommands(std::vector<slipway::Command> commands,
                                                               bool areFilesCovered);

} // namespace skerry
