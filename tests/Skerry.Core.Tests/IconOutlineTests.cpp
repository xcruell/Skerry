#include <algorithm>
#include <array>

#include <CppUnitTest.h>

#include "Domain/IconOutline.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace
{

constexpr int Side = 100;
constexpr IconOutline Red{0xFF0000, 0.1};

using Pixel = std::array<int, slipway::BytesPerPixel>;
constexpr Pixel Nothing{0, 0, 0, 0};
constexpr Pixel Blue{255, 0, 0, 255};
constexpr Pixel Line{0, 0, 255, 255};

// Blue where contains says so, and transparent elsewhere.
template <typename Contains> slipway::Picture Shape(Contains contains)
{
    slipway::Picture picture{{Side, Side}, std::vector<uint8_t>(slipway::ByteCount({Side, Side}))};
    for (int y = 0; y < Side; ++y)
    {
        for (int x = 0; x < Side; ++x)
        {
            if (contains(x, y))
            {
                uint8_t* const pixel =
                    picture.pixels.data() + slipway::ByteCount({Side, y}) + x * slipway::BytesPerPixel;
                pixel[0] = pixel[3] = 255;
            }
        }
    }
    return picture;
}

// Counts from the corner of the picture without its outline of ten pixels.
Pixel At(const slipway::Picture& picture, int x, int y)
{
    constexpr int Margin = 10;
    const uint8_t* const pixel = picture.pixels.data() +
                                 slipway::ByteCount({picture.size.width, y + Margin}) +
                                 (x + Margin) * slipway::BytesPerPixel;
    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}

} // namespace

TEST_CLASS(IconOutlineTests)
{
public:
    TEST_METHOD(TheLineSurroundsAFullImage)
    {
        const auto result = AddOutline(Shape([](int, int) { return true; }), Red);
        Assert::IsTrue(result.size == slipway::PixelSize{Side + 20, Side + 20});
        Assert::IsTrue(At(result, 0, 50) == Blue);
        Assert::IsTrue(At(result, -1, 50) == Line);
        Assert::IsTrue(At(result, -10, 50) == Line);
        // Outside of a corner, the line is round.
        Assert::IsTrue(At(result, -10, -10) == Nothing);
    }

    TEST_METHOD(TheLineFollowsACircle)
    {
        const auto result = AddOutline(Shape([](int x, int y) {
                                           const int right = x - 50;
                                           const int down = y - 50;
                                           return right * right + down * down <= 30 * 30;
                                       }),
                                       Red);
        Assert::IsTrue(At(result, 50, 50) == Blue);
        Assert::IsTrue(At(result, 50, 15) == Line);
        Assert::IsTrue(At(result, 50, 5) == Nothing);
        // As far from the center as above, but diagonally.
        Assert::IsTrue(At(result, 25, 25) == Line);
        Assert::IsTrue(At(result, 18, 18) == Nothing);
    }

    TEST_METHOD(AnEmptyImageStaysEmpty)
    {
        const auto result = AddOutline(Shape([](int, int) { return false; }), Red);
        Assert::IsTrue(std::ranges::all_of(result.pixels, [](uint8_t value) { return value == 0; }));
    }

    TEST_METHOD(WidthsFromADamagedFileAreLimited)
    {
        const auto shape = Shape([](int, int) { return true; });
        Assert::IsTrue(AddOutline(shape, {0, 1000}).size == slipway::PixelSize{Side + 30, Side + 30});
        Assert::IsTrue(AddOutline(shape, {0, -5}).size == slipway::PixelSize{Side + 2, Side + 2});
    }
};

} // namespace skerry::tests
