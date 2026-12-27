#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "Slipway.Core/Domain/Picture.h"
#include "Domain/FileItem.h"
#include "Slipway.Core/Domain/FileSize.h"

namespace skerry
{

// Local date and time in the format of the user, for example "23.12.2026 14:05". time is a FILETIME value in
// UTC. Empty if it is unknown, or so far away that Windows cannot show it.
[[nodiscard]] std::wstring FormatTime(uint64_t time);

// With the separators of the user, for example "1.234.567".
[[nodiscard]] std::wstring FormatCount(uint64_t count);

// "Folder", or the name Windows has for the type of a file, for example "Text Document".
[[nodiscard]] std::wstring DescribeType(const FileItem& item);

// For example 3:07 or 1:02:09.
[[nodiscard]] std::wstring FormatDuration(std::chrono::seconds duration);

// The short line below the name: "Folder", "1.46 KB" or "16 × 16 · 1.46 KB".
[[nodiscard]] std::wstring DescribeItem(const FileItem& item, std::optional<slipway::PixelSize> imageSize);

// For the footer: how many entries are selected, and how large their files are together. Empty without a
// selection.
[[nodiscard]] std::wstring DescribeSelection(size_t files, size_t folders, uint64_t bytes);

} // namespace skerry
