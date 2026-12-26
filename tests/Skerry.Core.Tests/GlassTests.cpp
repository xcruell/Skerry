#include <exception>
#include <future>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Platform/ShellThread.h"
#include "Shell/DesktopWallpaper.h"
#include "Themes/GlassMaterial.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

void AssertArea(const ScreenArea& expected, const ScreenArea& actual)
{
    Assert::IsTrue(expected == actual, std::to_wstring(actual.left)
                                           .append(L" " + std::to_wstring(actual.top))
                                           .append(L" " + std::to_wstring(actual.width))
                                           .append(L" " + std::to_wstring(actual.height))
                                           .c_str());
}

} // namespace

TEST_CLASS(GlassTests)
{
public:
    TEST_METHOD(ClearGlassChangesNothing)
    {
        const ColorValue color = SeeThrough({}, {255, 10, 120, 250});
        Assert::IsTrue(color.red == 10 && color.green == 120 && color.blue == 250);
    }

    TEST_METHOD(TheTintAndTheRangeAreApplied)
    {
        const GlassMaterial range{.darkest = 0.2f, .lightest = 0.6f};
        Assert::AreEqual(51, static_cast<int>(SeeThrough(range, {255, 0, 0, 0}).green));
        Assert::AreEqual(153, static_cast<int>(SeeThrough(range, {255, 255, 255, 255}).green));
        const ColorValue tinted = SeeThrough({.tint = {51, 255, 0, 0}}, {255, 0, 0, 100});
        Assert::IsTrue(tinted.red == 51 && tinted.green == 0 && tinted.blue == 80);
    }

    TEST_METHOD(SaturationKeepsGrayAsItIs)
    {
        const GlassMaterial strong{.saturation = 2};
        const ColorValue gray = SeeThrough(strong, {255, 90, 90, 90});
        Assert::IsTrue(gray.red == 90 && gray.green == 90 && gray.blue == 90);
        const ColorValue red = SeeThrough(strong, {255, 150, 90, 90});
        Assert::IsTrue(red.red > 150 && red.green < 90);
    }

    TEST_METHOD(ThePictureLiesWhereWindowsShowsIt)
    {
        const ScreenArea monitor{1920, 0, 1000, 500};
        const ScreenArea all{0, 0, 2920, 1080};
        const auto place = [&](WallpaperFit fit) { return PlaceWallpaper(fit, {200, 200}, monitor, all); };
        AssertArea({2320, 150, 200, 200}, place(WallpaperFit::Center));
        AssertArea({1920, 0, 200, 200}, place(WallpaperFit::Tile));
        AssertArea(monitor, place(WallpaperFit::Stretch));
        AssertArea({2170, 0, 500, 500}, place(WallpaperFit::Fit));
        AssertArea({1920, -250, 1000, 1000}, place(WallpaperFit::Fill));
        AssertArea({0, -920, 2920, 2920}, place(WallpaperFit::Span));
    }

    TEST_METHOD(TheDesktopOfThisComputerCanBeRead)
    {
        std::string error;
        std::promise<DesktopWallpaper::Picture> first;
        ShellThread thread{[&] {
            try
            {
                throw;
            }
            catch (const std::exception& exception)
            {
                error = exception.what();
            }
            first.set_value(DesktopWallpaper::Picture{});
        }};
        const DesktopWallpaper wallpaper{thread};
        wallpaper.Read({}, [&](Result<DesktopWallpaper::Picture> picture) {
            Assert::IsTrue(picture.HasValue());
            first.set_value(std::move(picture).Value());
        });
        const DesktopWallpaper::Picture picture = first.get_future().get();
        Assert::AreEqual(std::string{}, error);
        for (const BlurredDesktop& desktop : picture.desktops)
        {
            const PixelSize size = desktop.picture.size;
            Assert::IsTrue(size.width > 0 && size.height > 0);
            Assert::AreEqual<size_t>(static_cast<size_t>(size.width) * size.height * 4,
                                     desktop.picture.pixels.size());
        }

        // Nothing has changed, so nothing is reported again.
        std::promise<void> done;
        bool isReported = false;
        wallpaper.Read(picture.description, [&](auto&&) { isReported = true; });
        thread.Post([&] { done.set_value(); });
        done.get_future().wait();
        Assert::IsFalse(isReported);
    }
};

} // namespace skerry::tests
