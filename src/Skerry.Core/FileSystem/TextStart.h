#pragma once

#include <optional>
#include <string>

#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// Reads the beginning of a text file, at most 64 KB. Nothing for files that do not contain text. Blocks, and
// downloads cloud files: call it only for files with local content, and never on the UI thread.
[[nodiscard]] slipway::Result<std::optional<std::wstring>> ReadTextStart(const std::wstring& path);

} // namespace skerry
