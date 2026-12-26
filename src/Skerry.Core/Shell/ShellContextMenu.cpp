#include "ShellContextMenu.h"

#include <utility>

namespace skerry
{

namespace
{

slipway::Result<bool> ShowMenu(const ShellMenuRequest& request)
{
    const auto menu = ShellMenu::Create(request);
    if (!menu.HasValue())
    {
        return menu.Error();
    }
    const UINT command = menu.Value().Track();
    return command == 0 ? slipway::Result<bool>{false} : menu.Value().Run(command);
}

} // namespace

ShellContextMenu::ShellContextMenu(slipway::ShellThread& thread) noexcept : m_thread{thread} {}

void ShellContextMenu::Show(Request request, std::function<void(slipway::Result<bool>)> completed)
{
    m_thread.Post(
        [request = std::move(request), completed = std::move(completed)] { completed(ShowMenu(request)); });
}

} // namespace skerry
