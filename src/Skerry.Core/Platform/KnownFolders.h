#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

namespace skerry
{

// %LOCALAPPDATA%\Skerry\logs of the current user. The folder may not exist yet.
[[nodiscard]] std::filesystem::path LogDirectory();

// %LOCALAPPDATA%\Skerry\updates of the current user, for downloaded versions. Exists only during an update.
[[nodiscard]] std::filesystem::path UpdateDirectory();

// %APPDATA%\Skerry\settings.json of the current user. May not exist yet.
[[nodiscard]] std::filesystem::path SettingsFile();

// The folder of the current user, for example C:\Users\Name.
[[nodiscard]] std::filesystem::path UserDirectory();

// The folder that contains the running program.
[[nodiscard]] std::filesystem::path ProgramDirectory();

// Where Windows stores the network locations of the current user. May not exist.
[[nodiscard]] std::filesystem::path NetworkLocationsDirectory();

enum class SpecialFolder
{
    Home,
    Desktop,
    Documents,
    Downloads,
    Music,
    Pictures,
    Videos,
};

// Which folder of the user this is, wherever they moved it. Empty for all other folders.
[[nodiscard]] std::optional<SpecialFolder> IdentifySpecialFolder(std::wstring_view path);

} // namespace skerry
