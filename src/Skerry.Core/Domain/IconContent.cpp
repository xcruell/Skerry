#include "IconContent.h"

#include <algorithm>
#include <cstdint>

namespace skerry
{

namespace
{

constexpr size_t Alpha = 3;

const uint8_t* PixelAt(const slipway::Picture& picture, int x, int y)
{
    return picture.pixels.data() + slipway::ByteCount({y * picture.size.width + x, 1});
}

// The frame that Windows draws is transparent for the most part, and has no gaps.
bool HasFaintFrame(const slipway::Picture& picture)
{
    // The outermost line is only a shadow, which is missing in the corners.
    constexpr int Line = 1;
    constexpr uint8_t Strongest = 0x80;
    const int last = picture.size.width - 1 - Line;
    const auto isFaint = [&](int x, int y) {
        const uint8_t alpha = PixelAt(picture, x, y)[Alpha];
        return alpha > 0 && alpha < Strongest;
    };
    // The corners are round.
    constexpr int Corner = 4;
    for (int place = Corner; place <= last - Corner; ++place)
    {
        if (!isFaint(place, Line) || !isFaint(place, last) || !isFaint(Line, place) || !isFaint(last, place))
        {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<slipway::Picture> CutOutOfFrame(const slipway::Picture& picture)
{
    constexpr int SmallestWithFrame = 56;
    const int side = picture.size.width;
    if (side < SmallestWithFrame || side != picture.size.height || !HasFaintFrame(picture))
    {
        return std::nullopt;
    }
    // As far as the frame can reach.
    const int border = std::max(5, side / 32);
    int margin = side;
    for (int y = border; y < side - border; ++y)
    {
        for (int x = border; x < side - border; ++x)
        {
            if (PixelAt(picture, x, y)[Alpha] != 0)
            {
                margin = std::min({margin, x, y, side - 1 - x, side - 1 - y});
            }
        }
    }
    if (margin == side || margin == border)
    {
        // Empty, or an icon of this size that has a faint edge itself.
        return std::nullopt;
    }
    const int length = side - 2 * margin;
    slipway::Picture icon{.size = {length, length}};
    icon.pixels.reserve(slipway::ByteCount(icon.size));
    for (int y = margin; y < side - margin; ++y)
    {
        const uint8_t* const start = PixelAt(picture, margin, y);
        icon.pixels.insert(icon.pixels.end(), start, start + slipway::ByteCount({length, 1}));
    }
    return icon;
}

bool IsOnlyBlackOrWhite(const slipway::Picture& picture)
{
    constexpr int Dark = 0x48;
    constexpr int Light = 0xC8;
    constexpr uint8_t Visible = 0x40;
    size_t visible = 0;
    size_t dark = 0;
    size_t light = 0;
    for (size_t index = 0; index < picture.pixels.size(); index += slipway::BytesPerPixel)
    {
        const int alpha = picture.pixels[index + Alpha];
        if (alpha < Visible)
        {
            continue;
        }
        ++visible;
        const auto [lowest, highest] =
            std::minmax({picture.pixels[index], picture.pixels[index + 1], picture.pixels[index + 2]});
        dark += highest * 0xFF / alpha <= Dark;
        light += lowest * 0xFF / alpha >= Light;
    }
    const size_t all = picture.pixels.size() / slipway::BytesPerPixel;
    // Smoothed edges and tiny details do not make it easier to see.
    constexpr double AlmostAll = 0.95;
    const bool hasBackground = static_cast<double>(visible) >= AlmostAll * static_cast<double>(all);
    return visible > 0 && !hasBackground &&
           static_cast<double>(std::max(dark, light)) >= AlmostAll * static_cast<double>(visible);
}

} // namespace skerry
