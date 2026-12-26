#pragma once

#include <map>
#include <string>
#include <string_view>

#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

using slipway::PathLess;

// Something the user has chosen for single folders.
template <typename Value> using PathMap = std::map<std::wstring, Value, PathLess>;

// Whether path is folder itself, or lies somewhere below it.
[[nodiscard]] bool IsInside(std::wstring_view path, std::wstring_view folder);

// After a folder was renamed: its value and those of everything below it follow. Returns whether there were
// any.
template <typename Value>
bool FollowRename(PathMap<Value>& values, std::wstring_view oldPath, std::wstring_view newPath)
{
    PathMap<Value> moved;
    for (auto entry = values.begin(); entry != values.end();)
    {
        if (IsInside(entry->first, oldPath))
        {
            moved.insert_or_assign(std::wstring{newPath} + entry->first.substr(oldPath.size()),
                                   std::move(entry->second));
            entry = values.erase(entry);
        }
        else
        {
            ++entry;
        }
    }
    const bool hasMoved = !moved.empty();
    for (auto& [path, value] : moved)
    {
        values.insert_or_assign(path, std::move(value));
    }
    return hasMoved;
}

} // namespace skerry
