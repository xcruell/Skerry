#pragma once

#include <filesystem>

namespace skerry
{

// %LOCALAPPDATA%\Skerry\logs of the current user. The folder may not exist yet.
[[nodiscard]] std::filesystem::path LogDirectory();

} // namespace skerry
