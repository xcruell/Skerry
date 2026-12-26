#include <Windows.h>
#include <CppUnitTest.h>

#include "Domain/IconContent.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

struct Color
{
    uint8_t value;
    uint8_t alpha;
};

slipway::Picture Fill(int side, auto colorAt)
{
    slipway::Picture picture{.size = {side, side}};
    for (int y = 0; y < side; ++y)
    {
        for (int x = 0; x < side; ++x)
        {
            const Color color = colorAt(x, y);
            picture.pixels.insert(picture.pixels.end(), {color.value, color.value, color.value, color.alpha});
        }
    }
    return picture;
}

bool IsWithin(int x, int y, int start, int end)
{
    return x >= start && x < end && y >= start && y < end;
}

} // namespace

TEST_CLASS(IconContentTests)
{
public:
    TEST_METHOD(CutsSmallIconsOutOfTheFrameOfWindows)
    {
        const auto framed = Fill(96, [](int x, int y) {
            return !IsWithin(x, y, 2, 94)   ? Color{20, 40}
                   : IsWithin(x, y, 27, 69) ? Color{200, 255}
                                            : Color{};
        });
        const auto icon = CutOutOfFrame(framed);
        Assert::IsTrue(icon.has_value());
        Assert::IsTrue(icon->size == slipway::PixelSize{42, 42});
        Assert::IsTrue(icon->pixels == Fill(42, [](int, int) { return Color{200, 255}; }).pixels);
    }

    TEST_METHOD(LeavesOtherIconsAlone)
    {
        const auto full = Fill(96, [](int, int) { return Color{200, 255}; });
        Assert::IsFalse(CutOutOfFrame(full).has_value());
        const auto strongFrame = Fill(96, [](int x, int y) {
            return !IsWithin(x, y, 4, 92) || IsWithin(x, y, 40, 56) ? Color{200, 255} : Color{};
        });
        Assert::IsFalse(CutOutOfFrame(strongFrame).has_value());
        const auto unframed =
            Fill(96, [](int x, int y) { return IsWithin(x, y, 27, 69) ? Color{200, 255} : Color{}; });
        Assert::IsFalse(CutOutOfFrame(unframed).has_value());
        const auto glass = Fill(96, [](int, int) { return Color{40, 60}; });
        Assert::IsFalse(CutOutOfFrame(glass).has_value());
        const auto emptyFrame =
            Fill(96, [](int x, int y) { return IsWithin(x, y, 2, 94) ? Color{} : Color{20, 40}; });
        Assert::IsFalse(CutOutOfFrame(emptyFrame).has_value());
        Assert::IsFalse(CutOutOfFrame({}).has_value());
    }

    TEST_METHOD(RecognizesIconsThatCouldBeInvisible)
    {
        const auto draw = [](uint8_t value, int size) {
            return Fill(16,
                        [=](int x, int y) { return IsWithin(x, y, 0, size) ? Color{value, 255} : Color{}; });
        };
        Assert::IsTrue(IsOnlyBlackOrWhite(draw(10, 12)));
        Assert::IsTrue(IsOnlyBlackOrWhite(draw(250, 12)));
        Assert::IsFalse(IsOnlyBlackOrWhite(draw(128, 12)));
        // It has a background of its own.
        Assert::IsFalse(IsOnlyBlackOrWhite(draw(10, 16)));
        Assert::IsFalse(IsOnlyBlackOrWhite(draw(10, 0)));
    }
};

} // namespace skerry::tests
