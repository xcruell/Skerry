#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <Windows.h>

#include "Slipway.Core/Domain/Picture.h"
#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// Meant to be shown 1:1 in physical pixels.
struct Thumbnail : slipway::Picture
{
    // Size of the image file itself. Empty for everything that is not an image, or could not be decoded.
    std::optional<slipway::PixelSize> originalSize;
    bool isTransparent{};
    // Only shown until the final one is loaded.
    bool isPlaceholder{};
    // Set for a shortcut to a folder that has no icon of its own. It has no pixels, because the folder looks
    // the way Skerry shows it.
    std::wstring linkedFolder;
};

struct ThumbnailRequest
{
    std::wstring path;
    // Part of the cache key, so that a changed file gets a new thumbnail.
    uint64_t modified{};
    // False for cloud placeholders: only the icon is loaded, nothing is downloaded. Empty if unknown, then
    // ThumbnailService finds out.
    std::optional<bool> mayReadContent{true};
    // The longer side of the result in physical pixels.
    int pixelSize{};

    [[nodiscard]] bool operator==(const ThumbnailRequest&) const = default;
};

// Scales an image so that its longer side fills targetSize, with hard pixel edges. Uses a whole factor, so
// that all pixels are equally large, unless that would leave the target clearly unfilled.
[[nodiscard]] slipway::PixelSize PixelArtSize(slipway::PixelSize original, int targetSize);

// The pixels of a bitmap of Windows, with or without transparency.
[[nodiscard]] Thumbnail ReadBitmap(HBITMAP bitmap);

// Whether something lies behind these premultiplied BGRA pixels.
[[nodiscard]] bool HasTransparency(const std::vector<uint8_t>& pixels);

// The icon that all files with this extension share. It is found without touching any file.
[[nodiscard]] slipway::Result<std::shared_ptr<const Thumbnail>> LoadTypeIcon(const std::wstring& extension,
                                                                             int pixelSize);

// A preview that Windows has kept from an earlier time, or null if there is none in this
// size.
[[nodiscard]] std::shared_ptr<const Thumbnail> FindStoredThumbnail(const ThumbnailRequest& request);

// Loads a preview or the icon of a file or folder. Blocks. Needs COM on the calling thread.
[[nodiscard]] slipway::Result<std::shared_ptr<const Thumbnail>> LoadThumbnail(
    const ThumbnailRequest& request);

} // namespace skerry
