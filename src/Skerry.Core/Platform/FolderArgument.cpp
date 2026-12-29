#include "Platform/FolderArgument.h"

#include <string_view>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

constexpr std::wstring_view FolderName = L"--folder";

} // namespace

std::wstring ArgumentsForFolder(std::wstring folder)
{
    // Only drives end with a backslash. A single one would swallow the closing quotation mark.
    if (folder.ends_with(L'\\'))
    {
        folder += L'\\';
    }
    return std::wstring{FolderName} + L" \"" + folder + L"\"";
}

std::optional<std::wstring> FolderFrom(const wchar_t* commandLine)
{
    int count = 0;
    const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(commandLine, &count)};
    THROW_LAST_ERROR_IF_NULL(arguments);
    return count == 3 && arguments[1] == FolderName ? std::optional<std::wstring>{arguments[2]}
                                                    : std::nullopt;
}

} // namespace skerry
