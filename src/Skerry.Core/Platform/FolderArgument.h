#pragma once

#include <optional>
#include <string>

namespace skerry
{

// A window that shows one folder is a Skerry of its own, which gets the folder in its command line.
[[nodiscard]] std::wstring ArgumentsForFolder(std::wstring folder);

// The folder that such a command line names, unchecked. Empty for every other one.
[[nodiscard]] std::optional<std::wstring> FolderFrom(const wchar_t* commandLine);

} // namespace skerry
