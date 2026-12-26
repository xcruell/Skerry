#include "IconOutline.h"

#include <algorithm>
#include <cmath>

namespace skerry
{

namespace
{

// More than any distance in a picture, squared.
constexpr float Far = 1e12f;
constexpr size_t Alpha = 3;

// Replaces the squared distances of one row or column by the lowest ones that are possible with a step along
// it (Felzenszwalb and Huttenlocher, "Distance Transforms of Sampled Functions").
void Spread(float* values, size_t count, size_t stride, std::vector<float>& copy,
            std::vector<size_t>& centers, std::vector<float>& borders)
{
    for (size_t index = 0; index < count; ++index)
    {
        copy[index] = values[index * stride];
    }
    const auto borderOf = [&](size_t left, size_t right) {
        const auto position = [&](size_t index) {
            const auto place = static_cast<float>(index);
            return copy[index] + place * place;
        };
        return (position(right) - position(left)) / (2 * static_cast<float>(right - left));
    };
    size_t last = 0;
    centers[0] = 0;
    borders[0] = -Far;
    for (size_t index = 1; index < count; ++index)
    {
        float border = borderOf(centers[last], index);
        while (last > 0 && border <= borders[last])
        {
            --last;
            border = borderOf(centers[last], index);
        }
        ++last;
        centers[last] = index;
        borders[last] = border;
    }
    size_t current = 0;
    for (size_t index = 0; index < count; ++index)
    {
        const auto place = static_cast<float>(index);
        while (current < last && borders[current + 1] < place)
        {
            ++current;
        }
        const float step = place - static_cast<float>(centers[current]);
        values[index * stride] = copy[centers[current]] + step * step;
    }
}

// For every pixel the distance to the nearest one that belongs to the shape.
std::vector<float> DistancesToShape(const slipway::Picture& picture)
{
    constexpr uint8_t HalfVisible = 128;
    const auto width = static_cast<size_t>(picture.size.width);
    const auto height = static_cast<size_t>(picture.size.height);
    std::vector<float> distances(width * height);
    for (size_t index = 0; index < distances.size(); ++index)
    {
        distances[index] = picture.pixels[index * slipway::BytesPerPixel + Alpha] >= HalfVisible ? 0.0f : Far;
    }
    const size_t longest = std::max(width, height);
    std::vector<float> copy(longest);
    std::vector<size_t> centers(longest);
    std::vector<float> borders(longest);
    for (size_t column = 0; column < width; ++column)
    {
        Spread(distances.data() + column, height, width, copy, centers, borders);
    }
    for (size_t row = 0; row < height; ++row)
    {
        Spread(distances.data() + row * width, width, 1, copy, centers, borders);
    }
    std::ranges::transform(distances, distances.begin(), [](float squared) { return std::sqrt(squared); });
    return distances;
}

slipway::Picture AddMargin(const slipway::Picture& picture, int margin)
{
    slipway::Picture larger{{picture.size.width + 2 * margin, picture.size.height + 2 * margin}, {}};
    larger.pixels.resize(slipway::ByteCount(larger.size));
    const size_t rowBytes = slipway::ByteCount({picture.size.width, 1});
    for (int row = 0; row < picture.size.height; ++row)
    {
        const size_t target = slipway::ByteCount({larger.size.width, row + margin}) +
                              static_cast<size_t>(margin) * slipway::BytesPerPixel;
        std::copy_n(picture.pixels.data() + static_cast<size_t>(row) * rowBytes, rowBytes,
                    larger.pixels.data() + target);
    }
    return larger;
}

} // namespace

slipway::Picture AddOutline(const slipway::Picture& picture, const IconOutline& outline)
{
    const double share = std::clamp(outline.width, IconOutline::Thinnest, IconOutline::Thickest);
    const double width = std::max(1.0, share * std::max(picture.size.width, picture.size.height));
    slipway::Picture result = AddMargin(picture, static_cast<int>(std::ceil(width)));
    const std::vector<float> distances = DistancesToShape(result);
    constexpr float Full = 255;
    // In the order of the pixels: blue, green, red, alpha.
    const float line[]{static_cast<float>(outline.color & 0xFF),
                       static_cast<float>(outline.color >> 8 & 0xFF),
                       static_cast<float>(outline.color >> 16 & 0xFF), Full};
    for (size_t index = 0; index < distances.size(); ++index)
    {
        uint8_t* const pixel = result.pixels.data() + index * slipway::BytesPerPixel;
        // The outer edge of the line is soft.
        const float strength = std::clamp(static_cast<float>(width) + 1 - distances[index], 0.0f, 1.0f);
        const float behind = strength * (1 - static_cast<float>(pixel[Alpha]) / Full);
        for (size_t channel = 0; channel < slipway::BytesPerPixel; ++channel)
        {
            const float value = static_cast<float>(pixel[channel]) + line[channel] * behind;
            pixel[channel] = static_cast<uint8_t>(std::min(std::lround(value), 255L));
        }
    }
    return result;
}

} // namespace skerry
