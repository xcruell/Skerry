#include <cstdlib>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Shell/MenuHost.h"

// Runs the menu extensions of other programs for Skerry, so that Skerry survives their crashes. Skerry starts
// it with the two ends of its pipes.
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int)
{
    try
    {
        // A crash in here only costs some menu entries. Windows should not show a message about it.
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        int count = 0;
        const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(GetCommandLineW(), &count)};
        THROW_LAST_ERROR_IF_NULL(arguments);
        if (count != 3)
        {
            return E_INVALIDARG;
        }
        const auto toHandle = [](const wchar_t* text) {
            return wil::unique_handle{ULongToHandle(std::wcstoul(text, nullptr, 10))};
        };
        const wil::unique_handle requests = toHandle(arguments[1]);
        const wil::unique_handle replies = toHandle(arguments[2]);
        return skerry::RunMenuHost(requests.get(), replies.get());
    }
    catch (...)
    {
        // Skerry reports the exit code.
        return wil::ResultFromCaughtException();
    }
}
