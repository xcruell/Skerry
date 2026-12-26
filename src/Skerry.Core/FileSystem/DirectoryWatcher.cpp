#include "DirectoryWatcher.h"

#include <utility>

namespace skerry
{

DirectoryWatcher::DirectoryWatcher(wil::unique_folder_watcher_nothrow watcher) noexcept
    : m_watcher{std::move(watcher)}
{
}

slipway::Result<DirectoryWatcher> DirectoryWatcher::Watch(const slipway::FolderPath& folder,
                                                          std::function<void()> onChange)
{
    constexpr auto Events = wil::FolderChangeEvents::FileName | wil::FolderChangeEvents::DirectoryName |
                            wil::FolderChangeEvents::Attributes | wil::FolderChangeEvents::FileSize |
                            wil::FolderChangeEvents::LastWriteTime;
    constexpr bool IsRecursive = false;
    wil::unique_folder_watcher_nothrow watcher;
    const HRESULT result = watcher.create(slipway::ToExtendedPath(folder.Text()).c_str(), IsRecursive, Events,
                                          [onChange = std::move(onChange)] { onChange(); });
    if (FAILED(result))
    {
        return slipway::FileError::FromHresult(result, folder.Text());
    }
    return DirectoryWatcher{std::move(watcher)};
}

} // namespace skerry
