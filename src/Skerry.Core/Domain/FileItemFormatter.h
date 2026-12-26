#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "Domain/FileItem.h"

namespace skerry
{

struct PixelSize
{
    int width{};
    int height{};

    [[nodiscard]] bool operator==(const PixelSize&) const = default;
};

// For example "1,46 KB".
[[nodiscard]] std::wstring FormatSize(uint64_t bytes);

// Local date and time in the format of the user, for example "23.12.2026 14:05".
[[nodiscard]] std::wstring FormatModified(const FileItem& item);

// "Ordner", or the name Windows has for the type of a file, for example "Textdokument".
[[nodiscard]] std::wstring DescribeType(const FileItem& item);

// For example 3:07 or 1:02:09.
[[nodiscard]] std::wstring FormatDuration(std::chrono::seconds duration);

// The short line below the name: "Folder", "1.46 KB" or "16 × 16 · 1.46 KB".
[[nodiscard]] std::wstring DescribeItem(const FileItem& item, std::optional<PixelSize> imageSize);

// For the footer: how many entries are selected, and how large their files are together. Empty without a
// selection.
[[nodiscard]] std::wstring DescribeSelection(size_t files, size_t folders, uint64_t bytes);

} // namespace skerry
