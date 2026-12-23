#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Domain/FileError.h"
#include "Platform/ShellThread.h"

namespace skerry
{

// Opens files and the dialogs that Windows has for them. onFailure runs on the shell thread. Cancelling, for
// example the security prompt, is not a failure.
class FileLauncher
{
public:
    using FailureHandler = std::function<void(const FileError&)>;

    explicit FileLauncher(ShellThread& thread) noexcept;

    // Uses the program that is registered for the file, like a double-click in the Windows Explorer.
    void Open(std::wstring path, FailureHandler onFailure);
    // Lets the user choose a program.
    void OpenWith(std::wstring path, FailureHandler onFailure);
    // Common properties if there are several paths. All must lie in the same folder.
    void ShowProperties(std::vector<std::wstring> paths, FailureHandler onFailure);

private:
    ShellThread& m_thread;
};

} // namespace skerry
