#pragma once

#include <cstdint>

#include "Slipway.Core/Domain/Picture.h"

namespace skerry
{

struct IconOutline
{
    static constexpr double Thinnest = 0.01;
    static constexpr double Thickest = 0.15;

    // 0xRRGGBB
    uint32_t color{0xFFFFFF};
    // As a share of the longer side of the image.
    double width{0.05};

    [[nodiscard]] bool operator==(const IconOutline&) const = default;
};

// Draws a line around everything in the picture that is not transparent, whatever its shape. The picture
// grows by the line. Widths outside of the limits are adjusted to them.
[[nodiscard]] slipway::Picture AddOutline(const slipway::Picture& picture, const IconOutline& outline);

} // namespace skerry
