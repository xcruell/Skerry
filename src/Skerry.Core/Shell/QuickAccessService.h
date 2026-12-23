#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Domain/Result.h"
#include "Platform/ShellThread.h"

namespace skerry
{

struct PinnedFolder
{
    std::wstring name;
    std::wstring path;

    [[nodiscard]] bool operator==(const PinnedFolder&) const = default;
};

// Brings folders into the order of the given paths. Folders that are not among them follow at the end.
[[nodiscard]] std::vector<PinnedFolder> Arrange(std::vector<PinnedFolder> folders,
                                                const std::vector<std::wstring>& order);

// The folders pinned to the quick access of Windows, in the order chosen there.
class QuickAccessService
{
public:
    using Completion = std::function<void(Result<std::vector<PinnedFolder>>)>;

    explicit QuickAccessService(ShellThread& thread) noexcept;

    // completed runs on the shell thread.
    void ReadPinnedFolders(Completion completed);
    // Both also change the quick access of the Windows Explorer, and do nothing if there is nothing to
    // change. completed runs on the shell thread and receives an error if there was one.
    using ChangeCompletion = std::function<void(std::optional<FileError>)>;
    void Pin(std::wstring path, ChangeCompletion completed);
    void Unpin(std::wstring path, ChangeCompletion completed);

private:
    ShellThread& m_thread;
};

} // namespace skerry
