#include "FileLauncher.h"

#include <utility>

#include <Windows.h>
#include <ShlObj.h>
#include <shellapi.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Shell/ShellItems.h"

namespace skerry
{

namespace
{

// No verb: Windows then uses the default action of the file type. Returns a Windows error code.
// fileClass only counts together with SEE_MASK_CLASSNAME.
DWORD Execute(const std::wstring& path, const wchar_t* verb, ULONG mask, const wchar_t* fileClass = nullptr)
{
    // Programs expect the folder of their file as current folder.
    const std::wstring folder = path.substr(0, path.rfind(L'\\') + 1);
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = mask;
    info.lpVerb = verb;
    info.lpFile = path.c_str();
    info.lpDirectory = folder.c_str();
    info.nShow = SW_SHOWNORMAL;
    info.lpClass = fileClass;
    return ShellExecuteExW(&info) ? ERROR_SUCCESS : GetLastError();
}

DWORD ChooseProgram(const std::wstring& path)
{
    // Only the class for unknown files has this verb. Without naming it, Windows finds nothing for all types
    // that are registered. SHOpenWithDialog would block the thread until the user has chosen.
    return Execute(path, L"openas", SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI | SEE_MASK_CLASSNAME, L"Unknown");
}

void Report(DWORD error, const std::wstring& path, const FileLauncher::FailureHandler& onFailure)
{
    if (error != ERROR_SUCCESS && error != ERROR_CANCELLED)
    {
        onFailure(FileError::FromWin32(error, path));
    }
}

} // namespace

FileLauncher::FileLauncher(ShellThread& thread) noexcept : m_thread{thread} {}

void FileLauncher::Open(std::wstring path, FailureHandler onFailure)
{
    m_thread.Post([path = std::move(path), onFailure = std::move(onFailure)] {
        // Skerry shows errors itself.
        DWORD error = Execute(path, nullptr, SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI);
        // Lets the user choose a program, like the Windows Explorer does.
        if (error == ERROR_NO_ASSOCIATION)
        {
            error = ChooseProgram(path);
        }
        Report(error, path, onFailure);
    });
}

void FileLauncher::OpenWith(std::wstring path, FailureHandler onFailure)
{
    m_thread.Post([path = std::move(path), onFailure = std::move(onFailure)] {
        Report(ChooseProgram(path), path, onFailure);
    });
}

void FileLauncher::ShowProperties(std::vector<std::wstring> paths, FailureHandler onFailure)
{
    m_thread.Post([paths = std::move(paths), onFailure = std::move(onFailure)] {
        if (paths.size() == 1)
        {
            // The dialog belongs to the shell, not to a program, which the mask tells Windows.
            Report(Execute(paths.front(), L"properties", SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI),
                   paths.front(), onFailure);
            return;
        }
        const auto items = CreateShellItemArray(paths);
        if (!items.HasValue())
        {
            onFailure(items.Error());
            return;
        }
        wil::com_ptr<IDataObject> data;
        THROW_IF_FAILED(items.Value()->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data)));
        if (const HRESULT result = SHMultiFileProperties(data.get(), 0); FAILED(result))
        {
            onFailure(FileError::FromHresult(result, paths.front()));
        }
    });
}

} // namespace skerry
