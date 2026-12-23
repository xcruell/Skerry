#include "ProgramStart.h"

#include <format>

#include <Windows.h>
#include <wil/resource.h>
#include <wil/result.h>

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

} // namespace skerry
