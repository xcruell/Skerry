#include "FileItemFormatter.h"

#include <format>

#include <Windows.h>
#include <Shlwapi.h>
#include <wil/result.h>

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

std::wstring FormatCount(uint64_t count)
{
    wchar_t separator[8]{};
    THROW_LAST_ERROR_IF(
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, separator, ARRAYSIZE(separator)) == 0);
    std::wstring text = std::to_wstring(count);
    constexpr size_t GroupSize = 3;
    for (size_t position = text.size(); position > GroupSize;)
    {
        position -= GroupSize;
        text.insert(position, separator);
    }
    return text;
}

std::wstring DescribeType(const slipway::FileItem& item)
{
    if (item.isFolder)
    {
        return slipway::CurrentTexts().folder();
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

std::wstring DescribeItem(const slipway::FileItem& item, std::optional<slipway::PixelSize> imageSize)
{
    if (item.isFolder)
    {
        return slipway::CurrentTexts().folder();
    }
    const std::wstring size = slipway::FormatSize(item.size);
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
    const std::wstring size = slipway::FormatSize(bytes);
    return std::format(L"{} · {}", count, folders == 0 ? size : texts.sizeWithoutFolders(size));
}

} // namespace skerry
