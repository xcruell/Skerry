#pragma once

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

// The short line below the name: "Ordner", "1,46 KB" or "16 × 16 · 1,46 KB".
[[nodiscard]] std::wstring DescribeItem(const FileItem& item, std::optional<PixelSize> imageSize);

} // namespace skerry
