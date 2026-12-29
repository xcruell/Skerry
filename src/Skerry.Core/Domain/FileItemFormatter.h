#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "Slipway.Core/Domain/Picture.h"
#include "Slipway.Core/Domain/FileItem.h"
#include "Slipway.Core/Domain/FileSize.h"

namespace skerry
{

// With the separators of the user, for example "1.234.567".
[[nodiscard]] std::wstring FormatCount(uint64_t count);

// "Folder", or the name Windows has for the type of a file, for example "Text Document".
[[nodiscard]] std::wstring DescribeType(const slipway::FileItem& item);

// For example 3:07 or 1:02:09.
[[nodiscard]] std::wstring FormatDuration(std::chrono::seconds duration);

// The short line below the name: "Folder", "1.46 KB" or "16 × 16 · 1.46 KB".
[[nodiscard]] std::wstring DescribeItem(const slipway::FileItem& item,
                                        std::optional<slipway::PixelSize> imageSize);

// For the footer: how many entries are selected, and how large their files are together. Empty without a
// selection.
[[nodiscard]] std::wstring DescribeSelection(size_t files, size_t folders, uint64_t bytes);

} // namespace skerry
