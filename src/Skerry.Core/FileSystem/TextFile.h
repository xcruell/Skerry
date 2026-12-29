#pragma once

#include <optional>
#include <stop_token>
#include <string>

#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// Both block, and download cloud files: Call them only for files with local content, and never on the UI
// thread.

// Reads the beginning of a text file, at most 64 KB. Nothing for files that do not contain text.
[[nodiscard]] slipway::Result<std::optional<std::wstring>> ReadTextStart(const std::wstring& path);

// Whether phrase appears anywhere in a text file, no matter whether in upper or lower case. Never in files
// that do not contain text. A stop request ends it early, and the result says nothing then.
[[nodiscard]] slipway::Result<bool> ContainsText(const std::wstring& path, const std::wstring& phrase,
                                                 const std::stop_token& stop);

} // namespace skerry
