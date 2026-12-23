#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Domain/FileError.h"

namespace skerry
{

// Lets the user drag files to any program, until the left mouse button is released. Returns immediately if it
// is not pressed. Call it on the UI thread, whose window goes on running in the meantime.
// The target copies or moves the files itself. Skerry never deletes anything afterwards.
[[nodiscard]] std::optional<FileError> DragFiles(const std::vector<std::wstring>& paths);

} // namespace skerry
