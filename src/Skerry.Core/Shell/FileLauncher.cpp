#include "FileLauncher.h"

#include <utility>

#include <Windows.h>
#include <shellapi.h>

namespace skerry
{

FileLauncher::FileLauncher(ShellThread& thread) noexcept : m_thread{thread} {}

void FileLauncher::Open(std::wstring path, std::function<void(const FileError&)> onFailure)
{
    m_thread.Post([path = std::move(path), onFailure = std::move(onFailure)] {
        // Programs expect the folder of their file as current folder.
        const std::wstring folder = path.substr(0, path.rfind(L'\\') + 1);

        SHELLEXECUTEINFOW info{};
        info.cbSize = sizeof(info);
        // No verb: Windows then uses the default action of the file type.
        info.lpFile = path.c_str();
        info.lpDirectory = folder.c_str();
        info.nShow = SW_SHOWNORMAL;
        // Skerry shows errors itself. For files without a program, see below.
        info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
        if (!ShellExecuteExW(&info))
        {
            const DWORD error = GetLastError();
            // Lets the user choose a program, like the Windows Explorer does.
            if (error == ERROR_NO_ASSOCIATION)
            {
                info.lpVerb = L"openas";
                info.fMask = SEE_MASK_NOASYNC;
                if (ShellExecuteExW(&info))
                {
                    return;
                }
            }
            if (const DWORD finalError = GetLastError(); finalError != ERROR_CANCELLED)
            {
                onFailure(FileError::FromWin32(finalError, path));
            }
        }
    });
}

} // namespace skerry
