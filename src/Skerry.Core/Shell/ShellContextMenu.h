#pragma once

#include <functional>

#include "Slipway.Core/Platform/ShellThread.h"
#include "Shell/ShellMenu.h"

namespace skerry
{

// Shows the classic menu of Windows. The code of other programs runs inside of Skerry.
class ShellContextMenu
{
public:
    // The thread is busy while the menu is open.
    explicit ShellContextMenu(slipway::ShellThread& thread) noexcept;

    using Request = ShellMenuRequest;
    // completed runs on the shell thread, after the chosen command has finished. It receives false if the
    // user chose none.
    void Show(Request request, std::function<void(slipway::Result<bool>)> completed);

private:
    slipway::ShellThread& m_thread;
};

} // namespace skerry
