#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace skerry
{

enum class DropAction
{
    // Dropping the files here makes no sense, for example a folder into itself.
    None,
    Copy,
    Move,
};

// What users know from the Windows Explorer: files move within a drive and are copied to another one. Ctrl
// always copies, Shift always moves.
[[nodiscard]] DropAction ChooseDropAction(const std::vector<std::wstring>& paths, std::wstring_view folder,
                                          bool isControlDown, bool isShiftDown);

// Whether path is an entry directly in folder.
[[nodiscard]] bool LiesIn(std::wstring_view path, std::wstring_view folder);

} // namespace skerry
