#pragma once

#include <functional>
#include <vector>

#include "Domain/PinnedFolder.h"
#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Platform/ShellThread.h"

namespace skerry
{

// The folders that the user has pinned to the quick access of Windows. Skerry has its own one and only
// imports from there.
class QuickAccessService
{
public:
    using Completion = std::function<void(slipway::Result<std::vector<PinnedFolder>>)>;

    explicit QuickAccessService(slipway::ShellThread& thread) noexcept;

    // In the order chosen in Windows. completed runs on the shell thread.
    void ReadPinnedFolders(Completion completed);

private:
    slipway::ShellThread& m_thread;
};

} // namespace skerry
