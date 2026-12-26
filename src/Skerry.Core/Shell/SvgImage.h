#pragma once

#include <optional>
#include <string>

#include "Shell/ThumbnailLoader.h"

namespace skerry
{

// Draws an SVG file so that its longer side has this many physical pixels. Windows has no thumbnails for
// them. Empty if Direct2D cannot read the file. It leaves out text and filters.
[[nodiscard]] std::optional<Thumbnail> DrawSvgFile(const std::wstring& path, int pixelSize);

} // namespace skerry
