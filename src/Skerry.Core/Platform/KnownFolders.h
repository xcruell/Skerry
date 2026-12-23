#pragma once

#include <filesystem>

namespace skerry
{

// %LOCALAPPDATA%\Skerry\logs of the current user. The folder may not exist yet.
[[nodiscard]] std::filesystem::path LogDirectory();

// The folder of the current user, for example C:\Users\Name.
[[nodiscard]] std::filesystem::path UserDirectory();

} // namespace skerry
