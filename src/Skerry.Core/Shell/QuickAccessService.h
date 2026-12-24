#pragma once

#include <functional>
#include <vector>

#include "Domain/PinnedFolder.h"
#include "Domain/Result.h"
#include "Platform/ShellThread.h"

namespace skerry
{

// The folders that the user has pinned to the quick access of Windows. Skerry has its own one and only
// imports from there.
class QuickAccessService
{
public:
    using Completion = std::function<void(Result<std::vector<PinnedFolder>>)>;

    explicit QuickAccessService(ShellThread& thread) noexcept;

    // In the order chosen in Windows. completed runs on the shell thread.
    void ReadPinnedFolders(Completion completed);

private:
    ShellThread& m_thread;
};

} // namespace skerry
