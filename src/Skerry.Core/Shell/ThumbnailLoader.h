#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Domain/FileItemFormatter.h"
#include "Domain/Result.h"

namespace skerry
{

// Premultiplied BGRA, top row first, without padding. Meant to be shown 1:1 in physical pixels.
struct Thumbnail
{
    PixelSize size;
    std::vector<uint8_t> pixels;
    // Size of the image file itself. Empty for everything that is not an image, or could not be decoded.
    std::optional<PixelSize> originalSize;
    // Whether something behind the image would be visible.
    bool isTransparent{};
};

struct ThumbnailRequest
{
    std::wstring path;
    // Part of the cache key, so that a changed file gets a new thumbnail.
    uint64_t modified{};
    // False for cloud placeholders: only the icon is loaded, nothing is downloaded.
    bool mayReadContent{true};
    // The longer side of the result in physical pixels.
    int pixelSize{};

    [[nodiscard]] bool operator==(const ThumbnailRequest&) const = default;
};

// Scales an image so that its longer side fills targetSize, with hard pixel edges. Uses a whole factor, so
// that all pixels are equally large, unless that would leave the target clearly unfilled.
[[nodiscard]] PixelSize PixelArtSize(PixelSize original, int targetSize);

// Loads a preview or the icon of a file or folder. Blocks. Needs COM on the calling thread.
[[nodiscard]] Result<std::shared_ptr<const Thumbnail>> LoadThumbnail(const ThumbnailRequest& request);

} // namespace skerry
