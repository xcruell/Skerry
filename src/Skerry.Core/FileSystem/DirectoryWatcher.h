#pragma once

#include <functional>

#include <Windows.h>
#include <wil/filesystem.h>

#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// Notices when entries of a folder appear, disappear or change, no matter which program does it. Does not say
// what has changed. Unlike a list of changes, this cannot overflow.
class DirectoryWatcher
{
public:
    // Blocks as long as reading the folder does. Never call it on the UI thread.
    // onChange runs on other threads, and must not throw. The destructor waits for it.
    [[nodiscard]] static slipway::Result<DirectoryWatcher> Watch(const slipway::FolderPath& folder,
                                                                 std::function<void()> onChange);

private:
    explicit DirectoryWatcher(wil::unique_folder_watcher_nothrow watcher) noexcept;

    wil::unique_folder_watcher_nothrow m_watcher;
};

} // namespace skerry
