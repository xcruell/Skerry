#pragma once

#include <optional>
#include <string>

namespace skerry
{

// What is written in a shortcut (.lnk). The target may not exist any more.
struct Shortcut
{
    std::wstring target;
    bool isFolder{};
    // The user or a program has chosen another icon than that of the target.
    bool hasOwnIcon{};
};

// Reads only the shortcut and does not look for the target, because that may lie on an unreachable drive.
// Empty for other files, if the shortcut is damaged, or if it leads to something without a path, such as an
// app from the store. Call only on a thread with COM.
[[nodiscard]] std::optional<Shortcut> ReadShortcut(const std::wstring& path);

} // namespace skerry
