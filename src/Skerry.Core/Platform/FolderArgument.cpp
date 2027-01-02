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
constexpr std::wstring_view ShowName = L"--show";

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

std::optional<StartFolder> StartFolderFrom(const wchar_t* commandLine)
{
    int count = 0;
    const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(commandLine, &count)};
    THROW_LAST_ERROR_IF_NULL(arguments);
    if (count != 3)
    {
        return std::nullopt;
    }
    const std::wstring path = arguments[2];
    if (arguments[1] == FolderName)
    {
        return StartFolder{.folder = path};
    }
    const size_t end = path.rfind(L'\\');
    if (arguments[1] != ShowName || end == std::wstring::npos)
    {
        return std::nullopt;
    }
    // With the backslash, because "C:" would be something else than "C:\".
    return StartFolder{.folder = path.substr(0, end + 1), .selected = path.substr(end + 1)};
}

} // namespace skerry
