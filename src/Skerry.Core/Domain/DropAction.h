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

// What happens to files that are dropped without holding a key.
enum class DropHabit
{
    // They move within a drive and are copied to another one.
    LikeExplorer,
    Move,
    Copy,
};

// Ctrl always copies. Shift does the opposite of the habit, or moves as in the Windows Explorer. Files never
// get a copy beside themselves without Ctrl, because users often let go of them right away.
[[nodiscard]] DropAction ChooseDropAction(const std::vector<std::wstring>& paths, std::wstring_view folder,
                                          bool isControlDown, bool isShiftDown,
                                          DropHabit habit = DropHabit::LikeExplorer);

// Whether path is an entry directly in folder.
[[nodiscard]] bool LiesIn(std::wstring_view path, std::wstring_view folder);

} // namespace skerry
