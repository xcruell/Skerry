#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Shell/ShellMenu.h"

namespace skerry
{

// What Skerry and its menu host (Skerry.MenuHost.exe) tell each other through pipes.
struct MenuHostRequest
{
    // Without it, the host runs command of the menu that it has read last, and ends.
    std::optional<ShellMenuRequest> menu;
    uint32_t command{};
};

struct MenuHostReply
{
    std::vector<ForeignEntry> entries;
    std::optional<slipway::FileError> error;
};

// False if the other side is gone.
[[nodiscard]] bool Send(HANDLE pipe, const MenuHostRequest& request);
[[nodiscard]] bool Send(HANDLE pipe, const MenuHostReply& reply);

// Wait for the next message. Empty if the other side is gone, or sends something that makes no sense.
[[nodiscard]] std::optional<MenuHostRequest> ReceiveRequest(HANDLE pipe);
[[nodiscard]] std::optional<MenuHostReply> ReceiveReply(HANDLE pipe);

} // namespace skerry
