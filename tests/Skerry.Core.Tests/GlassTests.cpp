#include <exception>
#include <future>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway.Core/Themes/DesktopWallpaper.h"
#include "Slipway.Core/Themes/GlassMaterial.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

void AssertArea(const slipway::ScreenArea& expected, const slipway::ScreenArea& actual)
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
        const slipway::ColorValue color = slipway::SeeThrough({}, {255, 10, 120, 250});
        Assert::IsTrue(color.red == 10 && color.green == 120 && color.blue == 250);
    }

    TEST_METHOD(TheTintAndTheRangeAreApplied)
    {
        const slipway::GlassMaterial range{.darkest = 0.2f, .lightest = 0.6f};
        Assert::AreEqual(51, static_cast<int>(slipway::SeeThrough(range, {255, 0, 0, 0}).green));
        Assert::AreEqual(153, static_cast<int>(slipway::SeeThrough(range, {255, 255, 255, 255}).green));
        const slipway::ColorValue tinted = slipway::SeeThrough({.tint = {51, 255, 0, 0}}, {255, 0, 0, 100});
        Assert::IsTrue(tinted.red == 51 && tinted.green == 0 && tinted.blue == 80);
    }

    TEST_METHOD(SaturationKeepsGrayAsItIs)
    {
        const slipway::GlassMaterial strong{.saturation = 2};
        const slipway::ColorValue gray = slipway::SeeThrough(strong, {255, 90, 90, 90});
        Assert::IsTrue(gray.red == 90 && gray.green == 90 && gray.blue == 90);
        const slipway::ColorValue red = slipway::SeeThrough(strong, {255, 150, 90, 90});
        Assert::IsTrue(red.red > 150 && red.green < 90);
    }

    TEST_METHOD(ThePictureLiesWhereWindowsShowsIt)
    {
        const slipway::ScreenArea monitor{1920, 0, 1000, 500};
        const slipway::ScreenArea all{0, 0, 2920, 1080};
        const auto place = [&](slipway::WallpaperFit fit) {
            return slipway::PlaceWallpaper(fit, {200, 200}, monitor, all);
        };
        AssertArea({2320, 150, 200, 200}, place(slipway::WallpaperFit::Center));
        AssertArea({1920, 0, 200, 200}, place(slipway::WallpaperFit::Tile));
        AssertArea(monitor, place(slipway::WallpaperFit::Stretch));
        AssertArea({2170, 0, 500, 500}, place(slipway::WallpaperFit::Fit));
        AssertArea({1920, -250, 1000, 1000}, place(slipway::WallpaperFit::Fill));
        AssertArea({0, -920, 2920, 2920}, place(slipway::WallpaperFit::Span));
    }

    TEST_METHOD(TheDesktopOfThisComputerCanBeRead)
    {
        std::string error;
        std::promise<slipway::DesktopWallpaper::Picture> first;
        slipway::ShellThread thread{[&] {
            try
            {
                throw;
            }
            catch (const std::exception& exception)
            {
                error = exception.what();
            }
            first.set_value(slipway::DesktopWallpaper::Picture{});
        }};
        const slipway::DesktopWallpaper wallpaper{thread};
        wallpaper.Read({}, [&](slipway::Result<slipway::DesktopWallpaper::Picture> picture) {
            Assert::IsTrue(picture.HasValue());
            first.set_value(std::move(picture).Value());
        });
        const slipway::DesktopWallpaper::Picture picture = first.get_future().get();
        Assert::AreEqual(std::string{}, error);
        for (const slipway::BlurredDesktop& desktop : picture.desktops)
        {
            const slipway::PixelSize size = desktop.picture.size;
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
