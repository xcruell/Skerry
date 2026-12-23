#include "FileItemFormatter.h"

#include <format>

#include <Windows.h>
#include <Shlwapi.h>
#include <wil/result.h>

namespace skerry
{

std::wstring DescribeItem(const FileItem& item, std::optional<PixelSize> imageSize)
{
    if (item.isFolder)
    {
        return L"Ordner";
    }
    wchar_t size[64]{};
    THROW_IF_FAILED(
        StrFormatByteSizeEx(item.size, SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, size, ARRAYSIZE(size)));
    return imageSize ? std::format(L"{} × {} · {}", imageSize->width, imageSize->height, size)
                     : std::wstring{size};
}

} // namespace skerry
