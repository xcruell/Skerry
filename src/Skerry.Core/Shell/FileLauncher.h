#pragma once

#include <functional>
#include <string>

#include "Domain/FileError.h"
#include "Platform/ShellThread.h"

namespace skerry
{

// Opens files with the program that is registered for them, like a double-click in the Windows Explorer.
class FileLauncher
{
public:
    explicit FileLauncher(ShellThread& thread) noexcept;

    // onFailure runs on the shell thread. Cancelling, for example the security prompt, is not a failure.
    void Open(std::wstring path, std::function<void(const FileError&)> onFailure);

private:
    ShellThread& m_thread;
};

} // namespace skerry
