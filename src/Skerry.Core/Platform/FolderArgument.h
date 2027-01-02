#pragma once

#include <optional>
#include <string>

namespace skerry
{

// A window that shows one folder is a Skerry of its own, which gets the folder in its command line.
[[nodiscard]] std::wstring ArgumentsForFolder(std::wstring folder);

// Where a window for one folder starts.
struct StartFolder
{
    std::wstring folder;
    // The name of an entry in it. May be empty.
    std::wstring selected;
};

// What such a command line names, unchecked. Other programs use --show <file>, to show a file in its folder.
// Empty for every other command line.
[[nodiscard]] std::optional<StartFolder> StartFolderFrom(const wchar_t* commandLine);

} // namespace skerry
