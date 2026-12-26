#pragma once

#include <vector>

#include "Slipway.Core/Domain/NewFileType.h"

namespace skerry
{

// What programs have registered for the menu "New" of the Windows Explorer, sorted by name. Text files are
// always there and come first. Looks at the types of all files, so it should not run on the UI thread.
[[nodiscard]] std::vector<slipway::NewFileType> ReadNewFileTypes();

} // namespace skerry
