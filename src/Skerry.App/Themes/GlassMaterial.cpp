// No WinUI: the tests check whether text on glass is readable.
#include "GlassMaterial.h"

#include <algorithm>
#include <cmath>

namespace skerry
{

namespace
{

// How much red, green and blue contribute to the brightness of a color.
constexpr std::array<float, 3> Brightness{0.2126f, 0.7152f, 0.0722f};

} // namespace

std::array<float, 20> GlassMatrix(const GlassMaterial& glass) noexcept
{
    const float tint = glass.tint.alpha / 255.0f;
    const float rest = 1 - tint;
    const std::array<uint8_t, 3> tintColor{glass.tint.red, glass.tint.green, glass.tint.blue};
    std::array<float, 20> matrix{};
    for (size_t output = 0; output < 3; ++output)
    {
        for (size_t input = 0; input < 3; ++input)
        {
            const float saturated =
                (input == output ? glass.saturation : 0) + (1 - glass.saturation) * Brightness[input];
            matrix[input * 4 + output] = rest * (glass.lightest - glass.darkest) * saturated;
        }
        matrix[12 + output] = rest * glass.darkest;
        matrix[16 + output] = tint * tintColor[output] / 255.0f;
    }
    matrix[15] = rest;
    matrix[19] = tint;
    return matrix;
}

ColorValue SeeThrough(const GlassMaterial& glass, ColorValue behind) noexcept
{
    const std::array<float, 20> matrix = GlassMatrix(glass);
    const std::array<float, 5> input{behind.red / 255.0f, behind.green / 255.0f, behind.blue / 255.0f, 1, 1};
    const auto channel = [&](size_t output) {
        float value = 0;
        for (size_t row = 0; row < input.size(); ++row)
        {
            value += input[row] * matrix[row * 4 + output];
        }
        return static_cast<uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255));
    };
    return {255, channel(0), channel(1), channel(2)};
}

} // namespace skerry
