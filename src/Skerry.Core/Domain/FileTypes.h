#pragma once

#include <string_view>

#include "Slipway.Core/Domain/FileItem.h"

namespace skerry
{

// Upper and lower case do not matter. extension starts with a dot.
[[nodiscard]] bool HasExtension(std::wstring_view path, std::wstring_view extension);

// Whether the file is an image that Windows decodes itself. That takes milliseconds. Previews by other
// programs can take seconds.
[[nodiscard]] bool IsImageFile(std::wstring_view path);
[[nodiscard]] bool IsSvgFile(std::wstring_view path);
[[nodiscard]] bool IsTextFile(std::wstring_view path);
[[nodiscard]] bool IsMidiFile(std::wstring_view path);
// Also lists of them.
[[nodiscard]] bool IsSongFile(std::wstring_view path);

enum class PreviewKind
{
    // Folders, and everything that would only show its icon.
    None,
    Image,
    Text,
    // Played with what Windows can decode.
    Video,
    Audio,
};
// What the large preview shows of an entry. Judges only by the name.
[[nodiscard]] PreviewKind PreviewKindOf(const slipway::FileItem& item);

} // namespace skerry
