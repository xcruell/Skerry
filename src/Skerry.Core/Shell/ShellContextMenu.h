#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Windows.h>

#include "Domain/Result.h"
#include "Platform/ShellThread.h"

namespace skerry
{

// The classic menu of Windows, in which other programs add their own entries. Their code runs inside of
// Skerry.
class ShellContextMenu
{
public:
    // The thread is busy while the menu is open.
    explicit ShellContextMenu(ShellThread& thread) noexcept;

    struct Request
    {
        // All in the same folder.
        std::vector<std::wstring> paths;
        // The menu of the empty area inside of the only path, instead of the one of the folder itself.
        bool isBackground{};
        // In pixels of the screen.
        POINT position{};
    };
    // completed runs on the shell thread, after the chosen command has finished. It receives false if the
    // user chose none.
    void Show(Request request, std::function<void(Result<bool>)> completed);

private:
    ShellThread& m_thread;
};

} // namespace skerry
