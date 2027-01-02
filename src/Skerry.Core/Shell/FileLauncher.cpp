#include "FileLauncher.h"

#include <utility>

#include <Windows.h>
#include <ShlObj.h>
#include <shellapi.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Slipway.Core/Shell/LinkTarget.h"
#include "Platform/FolderArgument.h"
#include "Platform/ProgramLayout.h"
#include "Shell/Shortcut.h"
#include "Shell/SiblingPrograms.h"
#include "Slipway.Core/Platform/ProgramStart.h"
#include "Slipway.Core/Shell/ShellItems.h"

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

DWORD StartProgram(const wchar_t* program, const std::wstring& arguments, const std::wstring& folder,
                   const wchar_t* verb)
{
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.lpFile = program;
    info.lpVerb = verb;
    info.lpParameters = arguments.c_str();
    info.lpDirectory = folder.c_str();
    info.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&info) ? ERROR_SUCCESS : GetLastError();
}

void Report(DWORD error, const std::wstring& path, const FileLauncher::FailureHandler& onFailure)
{
    if (error != ERROR_SUCCESS && error != ERROR_CANCELLED)
    {
        onFailure(slipway::FileError::FromWin32(error, path));
    }
}

// On the current thread.
void OpenHere(const std::wstring& path, const FileLauncher::FailureHandler& onFailure)
{
    // Skerry shows errors itself.
    DWORD error = Execute(path, nullptr, SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI);
    // Lets the user choose a program, like the Windows Explorer does.
    if (error == ERROR_NO_ASSOCIATION)
    {
        error = ChooseProgram(path);
    }
    Report(error, path, onFailure);
}

} // namespace

FileLauncher::FileLauncher(slipway::ShellThread& thread) noexcept : m_thread{thread} {}

void FileLauncher::Open(std::wstring path, FailureHandler onFailure)
{
    m_thread.Post([path = std::move(path), onFailure = std::move(onFailure)] { OpenHere(path, onFailure); });
}

void FileLauncher::OpenFile(std::wstring path, std::function<void(std::wstring)> openFolder,
                            FailureHandler onFailure)
{
    m_thread.Post(
        [path = std::move(path), openFolder = std::move(openFolder), onFailure = std::move(onFailure)] {
            const auto shortcut = ReadShortcut(path);
            shortcut && shortcut->isFolder ? openFolder(shortcut->target) : OpenHere(path, onFailure);
        });
}

void FileLauncher::OpenWith(std::wstring path, FailureHandler onFailure)
{
    m_thread.Post([path = std::move(path), onFailure = std::move(onFailure)] {
        Report(ChooseProgram(path), path, onFailure);
    });
}

void FileLauncher::OpenWith(std::wstring path, std::wstring programId, FailureHandler onFailure)
{
    m_thread.Post(
        [path = std::move(path), programId = std::move(programId), onFailure = std::move(onFailure)] {
            if (const auto error = OpenWithProgram(path, programId))
            {
                onFailure(*error);
            }
        });
}

void FileLauncher::OpenIn(std::filesystem::path program, std::vector<std::wstring> paths,
                          FailureHandler onFailure)
{
    m_thread.Post([program = std::move(program), paths = std::move(paths), onFailure = std::move(onFailure)] {
        if (const auto error = slipway::StartProgram(program, ArgumentsFor(paths)))
        {
            onFailure(*error);
        }
    });
}

void FileLauncher::OpenInNewWindow(std::wstring folder, FailureHandler onFailure)
{
    m_thread.Post([folder = std::move(folder), onFailure = std::move(onFailure)] {
        // Not through the launcher, which only knows how to start Skerry.
        if (const auto error = slipway::StartProgram(
                slipway::ProgramDirectory() / slipway::ProgramFileName(Identity), ArgumentsForFolder(folder)))
        {
            onFailure(*error);
        }
    });
}

void FileLauncher::FindPrograms(std::wstring path, int iconSize,
                                std::function<void(std::vector<ProgramChoice>)> found)
{
    m_thread.Post([path = std::move(path), iconSize, found = std::move(found)] {
        found(skerry::FindPrograms(path, iconSize));
    });
}

void FileLauncher::FindTarget(std::wstring link, std::function<void(std::wstring)> found,
                              FailureHandler onFailure)
{
    m_thread.Post([link = std::move(link), found = std::move(found), onFailure = std::move(onFailure)] {
        auto target = slipway::FindLinkTarget(link);
        target.HasValue() ? found(std::move(target).Value()) : onFailure(target.Error());
    });
}

void FileLauncher::RunAsAdministrator(std::wstring path, FailureHandler onFailure)
{
    m_thread.Post([path = std::move(path), onFailure = std::move(onFailure)] {
        Report(Execute(path, L"runas", SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI), path, onFailure);
    });
}

void FileLauncher::OpenTerminal(Terminal terminal, std::wstring folder, bool asAdministrator,
                                FailureHandler onFailure)
{
    m_thread.Post([terminal, folder = std::move(folder), asAdministrator, onFailure = std::move(onFailure)] {
        const TerminalStart start = StartOf(terminal, folder);
        Report(StartProgram(start.program, start.arguments, folder, asAdministrator ? L"runas" : nullptr),
               folder, onFailure);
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
        const auto items = slipway::CreateShellItemArray(paths);
        if (!items.HasValue())
        {
            onFailure(items.Error());
            return;
        }
        wil::com_ptr<IDataObject> data;
        THROW_IF_FAILED(items.Value()->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data)));
        if (const HRESULT result = SHMultiFileProperties(data.get(), 0); FAILED(result))
        {
            onFailure(slipway::FileError::FromHresult(result, paths.front()));
        }
    });
}

} // namespace skerry
