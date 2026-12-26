#include "FileItemFormatter.h"

#include <format>

#include <Windows.h>
#include <Shlwapi.h>
#include <wil/result.h>

#include "Language/Language.h"

namespace skerry
{

std::wstring FormatSize(uint64_t bytes)
{
    wchar_t size[64]{};
    THROW_IF_FAILED(
        StrFormatByteSizeEx(bytes, SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, size, ARRAYSIZE(size)));
    return size;
}

std::wstring FormatModified(const FileItem& item)
{
    if (item.modified == 0)
    {
        return {};
    }
    const ULARGE_INTEGER ticks{.QuadPart = item.modified};
    const FILETIME fileTime{ticks.LowPart, ticks.HighPart};
    SYSTEMTIME utc{};
    THROW_IF_WIN32_BOOL_FALSE(FileTimeToSystemTime(&fileTime, &utc));
    SYSTEMTIME local{};
    THROW_IF_WIN32_BOOL_FALSE(SystemTimeToTzSpecificLocalTimeEx(nullptr, &utc, &local));

    wchar_t date[80]{};
    THROW_LAST_ERROR_IF(GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &local, nullptr, date,
                                        ARRAYSIZE(date), nullptr) == 0);
    wchar_t time[80]{};
    THROW_LAST_ERROR_IF(GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &local, nullptr, time,
                                        ARRAYSIZE(time)) == 0);
    return std::format(L"{} {}", date, time);
}

std::wstring DescribeType(const FileItem& item)
{
    if (item.isFolder)
    {
        return CurrentTexts().folder();
    }
    const wchar_t* const extension = PathFindExtensionW(item.name.c_str());
    if (*extension == L'\0' || extension[1] == L'\0')
    {
        return CurrentTexts().file();
    }
    wchar_t name[256]{};
    DWORD length = ARRAYSIZE(name);
    // Windows usually names unknown types as well, but does not guarantee it.
    if (AssocQueryStringW(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_FRIENDLYDOCNAME, extension, nullptr, name,
                          &length) == S_OK)
    {
        return name;
    }
    std::wstring type{extension + 1};
    CharUpperBuffW(type.data(), static_cast<DWORD>(type.size()));
    return CurrentTexts().fileOfType(type);
}

std::wstring FormatDuration(std::chrono::seconds duration)
{
    const std::chrono::hh_mm_ss parts{duration};
    const auto minutes = parts.minutes().count();
    const auto seconds = parts.seconds().count();
    return parts.hours().count() > 0 ? std::format(L"{}:{:02}:{:02}", parts.hours().count(), minutes, seconds)
                                     : std::format(L"{}:{:02}", minutes, seconds);
}

std::wstring DescribeItem(const FileItem& item, std::optional<PixelSize> imageSize)
{
    if (item.isFolder)
    {
        return CurrentTexts().folder();
    }
    const std::wstring size = FormatSize(item.size);
    return imageSize ? std::format(L"{} × {} · {}", imageSize->width, imageSize->height, size) : size;
}

std::wstring DescribeSelection(size_t files, size_t folders, uint64_t bytes)
{
    if (files + folders == 0)
    {
        return {};
    }
    const Texts& texts = CurrentTexts();
    const std::wstring count = texts.selected(files + folders);
    if (files == 0)
    {
        return count;
    }
    // Adding up everything inside of the folders could take minutes.
    const std::wstring size = FormatSize(bytes);
    return std::format(L"{} · {}", count, folders == 0 ? size : texts.sizeWithoutFolders(size));
}

} // namespace skerry
