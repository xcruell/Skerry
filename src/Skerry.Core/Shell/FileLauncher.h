#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/FileError.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Shell/ProgramChoices.h"
#include "Shell/Terminal.h"

namespace skerry
{

// Opens files and the dialogs that Windows has for them. onFailure runs on the shell thread. Cancelling, for
// example the security prompt, is not a failure.
class FileLauncher
{
public:
    using FailureHandler = std::function<void(const slipway::FileError&)>;

    explicit FileLauncher(slipway::ShellThread& thread) noexcept;

    // Uses the program that is registered for the file, like a double-click in the Windows Explorer.
    void Open(std::wstring path, FailureHandler onFailure);
    // The same, but a shortcut to a folder goes to openFolder, because Windows would show it in its Explorer.
    // openFolder runs on the shell thread, too.
    void OpenFile(std::wstring path, std::function<void(std::wstring)> openFolder, FailureHandler onFailure);
    // Lets the user choose a program.
    void OpenWith(std::wstring path, FailureHandler onFailure);
    // Opens the file with one of its programs.
    void OpenWith(std::wstring path, std::wstring programId, FailureHandler onFailure);
    // Starts a program with all of the files at once.
    void OpenIn(std::filesystem::path program, std::vector<std::wstring> paths, FailureHandler onFailure);
    // In a Skerry of its own.
    void OpenInNewWindow(std::wstring folder, FailureHandler onFailure);
    // found runs on the shell thread, too.
    void FindPrograms(std::wstring path, int iconSize, std::function<void(std::vector<ProgramChoice>)> found);
    // Where a shortcut leads to. found runs on the shell thread, too.
    void FindTarget(std::wstring link, std::function<void(std::wstring)> found, FailureHandler onFailure);
    // Windows asks the user for permission.
    void RunAsAdministrator(std::wstring path, FailureHandler onFailure);
    void OpenTerminal(Terminal terminal, std::wstring folder, bool asAdministrator, FailureHandler onFailure);
    // Common properties if there are several paths. All must lie in the same folder.
    void ShowProperties(std::vector<std::wstring> paths, FailureHandler onFailure);

private:
    slipway::ShellThread& m_thread;
};

} // namespace skerry
