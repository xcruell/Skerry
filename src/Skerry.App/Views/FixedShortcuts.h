#pragma once

#include "Slipway/Settings/ShortcutsCard.h"
#include "ViewModels/CommandRegistry.h"

namespace skerry
{

// The keys that belong to a view, or of which there are many. The user cannot change them.
[[nodiscard]] std::vector<slipway::FixedShortcut> FixedShortcuts(const CommandRegistry& commands);

} // namespace skerry
