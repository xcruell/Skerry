#include "ProgramStart.h"

#include <format>

#include <Windows.h>
#include <TlHelp32.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

#include "Domain/FolderPath.h"

namespace skerry
{

namespace
{

// Returns a Windows error code.
DWORD Start(const std::filesystem::path& program, const std::wstring& arguments, DWORD flags,
            wil::unique_process_information& process)
{
    // CreateProcess may write into this text.
    std::wstring commandLine = std::format(L"\"{}\" {}", program.wstring(), arguments);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    return CreateProcessW(program.c_str(), commandLine.data(), nullptr, nullptr, FALSE, flags, nullptr,
                          program.parent_path().c_str(), &startup, &process)
               ? ERROR_SUCCESS
               : GetLastError();
}

} // namespace

std::optional<FileError> StartProgram(const std::filesystem::path& program, const std::wstring& arguments)
{
    wil::unique_process_information process;
    if (const DWORD error = Start(program, arguments, 0, process); error != ERROR_SUCCESS)
    {
        return FileError::FromWin32(error, program);
    }
    return std::nullopt;
}

std::optional<FileError> RunTool(const std::filesystem::path& program, const std::wstring& arguments)
{
    wil::unique_process_information process;
    if (const DWORD error = Start(program, arguments, CREATE_NO_WINDOW, process); error != ERROR_SUCCESS)
    {
        return FileError::FromWin32(error, program);
    }
    THROW_LAST_ERROR_IF(WaitForSingleObject(process.hProcess, INFINITE) == WAIT_FAILED);
    DWORD exitCode = 0;
    THROW_IF_WIN32_BOOL_FALSE(GetExitCodeProcess(process.hProcess, &exitCode));
    return exitCode == 0 ? std::nullopt : std::optional{FileError::FromWin32(ERROR_FILE_CORRUPT, program)};
}

void WaitForProcess(unsigned long processId)
{
    const wil::unique_process_handle process{OpenProcess(SYNCHRONIZE, FALSE, processId)};
    if (!process)
    {
        // Windows says this for numbers that no process has.
        THROW_LAST_ERROR_IF(GetLastError() != ERROR_INVALID_PARAMETER);
        return;
    }
    THROW_LAST_ERROR_IF(WaitForSingleObject(process.get(), INFINITE) == WAIT_FAILED);
}

bool IsRunningElsewhere(const std::filesystem::path& program)
{
    const wil::unique_tool_help_snapshot processes{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)};
    THROW_LAST_ERROR_IF(!processes);
    PROCESSENTRY32W entry{.dwSize = sizeof(entry)};
    for (BOOL found = Process32FirstW(processes.get(), &entry); found;
         found = Process32NextW(processes.get(), &entry))
    {
        // The list contains only file names, but those rule out almost everything.
        if (entry.th32ProcessID == GetCurrentProcessId() ||
            !IsSamePath(entry.szExeFile, program.filename().wstring()))
        {
            continue;
        }
        const wil::unique_process_handle process{
            OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID)};
        std::wstring path;
        // Fails if it has just ended, or belongs to another user. Installing then reports files in use.
        if (process && SUCCEEDED(wil::QueryFullProcessImageNameW(process.get(), 0, path)) &&
            IsSamePath(path, program.wstring()))
        {
            return true;
        }
    }
    THROW_LAST_ERROR_IF(GetLastError() != ERROR_NO_MORE_FILES);
    return false;
}

bool IsWindowsShuttingDown() noexcept
{
    return GetSystemMetrics(SM_SHUTTINGDOWN) != 0;
}

} // namespace skerry
