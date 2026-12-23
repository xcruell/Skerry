#include "StartOptions.h"

#include <cwchar>
#include <format>
#include <string_view>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

constexpr std::wstring_view InstallName = L"--install-update";
constexpr std::wstring_view InstalledName = L"--updated";

} // namespace

StartOptions StartOptions::Parse(const wchar_t* commandLine)
{
    int count = 0;
    const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(commandLine, &count)};
    THROW_LAST_ERROR_IF_NULL(arguments);

    StartOptions options;
    if (count == 4 && arguments[1] == InstallName)
    {
        options.installation = Installation{arguments[2], std::wcstoul(arguments[3], nullptr, 10)};
    }
    else if (count == 3 && arguments[1] == InstalledName)
    {
        options.finishedInstaller = std::wcstoul(arguments[2], nullptr, 10);
    }
    return options;
}

std::wstring StartOptions::Arguments() const
{
    if (installation)
    {
        // Ends with a file name, so no backslash can swallow the closing quotation mark.
        return std::format(L"{} \"{}\" {}", InstallName, installation->program.wstring(),
                           installation->processId);
    }
    return finishedInstaller ? std::format(L"{} {}", InstalledName, *finishedInstaller) : std::wstring{};
}

} // namespace skerry
