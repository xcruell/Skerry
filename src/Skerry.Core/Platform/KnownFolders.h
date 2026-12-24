#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace skerry
{

// %LOCALAPPDATA%\Skerry\logs of the current user. The folder may not exist yet.
[[nodiscard]] std::filesystem::path LogDirectory();

// %LOCALAPPDATA%\Skerry\updates of the current user, for downloaded versions. Exists only during an update.
[[nodiscard]] std::filesystem::path UpdateDirectory();

// %LOCALAPPDATA%\Skerry\program of the current user, where the program in a single file unpacks itself. Every
// build has a folder of its own there.
[[nodiscard]] std::filesystem::path UnpackedProgramDirectory();

// %LOCALAPPDATA%\Skerry\icons of the current user, for icons that the user has added. May not exist yet.
[[nodiscard]] std::filesystem::path IconDirectory();

// %APPDATA%\Skerry\settings.json of the current user. May not exist yet.
[[nodiscard]] std::filesystem::path SettingsFile();

// The folder of the current user, for example C:\Users\Name.
[[nodiscard]] std::filesystem::path UserDirectory();

[[nodiscard]] std::filesystem::path ProgramDirectory();

// What the user starts to open Skerry: the launcher, or Skerry itself if there is none.
[[nodiscard]] std::filesystem::path StartedProgram();

// Where Windows stores the network locations of the current user. May not exist.
[[nodiscard]] std::filesystem::path NetworkLocationsDirectory();

// Where Windows stores shortcuts to recently used files.
[[nodiscard]] std::filesystem::path RecentDirectory();

// The desktop of the current user, and the one that all users share.
[[nodiscard]] std::vector<std::filesystem::path> DesktopDirectories();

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

// The folders that Windows shows under "This PC", in the same order. They may not exist.
[[nodiscard]] std::vector<std::pair<SpecialFolder, std::filesystem::path>> ComputerFolders();

} // namespace skerry
