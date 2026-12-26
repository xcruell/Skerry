#include <Windows.h>
#include <CppUnitTest.h>

#include "Slipway.Core/Platform/PlatformCapabilities.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

TEST_CLASS(PlatformCapabilitiesTests)
{
public:
    TEST_METHOD(DetectReportsASupportedWindowsBuild)
    {
        Assert::IsTrue(slipway::PlatformCapabilities::Detect().WindowsBuild() >= 19045);
    }

    TEST_METHOD(SystemWindowBorderCanOnlyBeHiddenFromWindows11On)
    {
        Assert::IsFalse(slipway::PlatformCapabilities{19045}.CanHideSystemWindowBorder());
        Assert::IsFalse(slipway::PlatformCapabilities{21999}.CanHideSystemWindowBorder());
        Assert::IsTrue(slipway::PlatformCapabilities{22000}.CanHideSystemWindowBorder());
    }

    TEST_METHOD(WindowCornersAreRoundedBySystemFromWindows11On)
    {
        Assert::IsFalse(slipway::PlatformCapabilities{19045}.RoundsWindowCorners());
        Assert::IsTrue(slipway::PlatformCapabilities{22000}.RoundsWindowCorners());
    }

    TEST_METHOD(TheDesktopPictureIsOfferedFromWindows11On)
    {
        Assert::IsFalse(slipway::PlatformCapabilities{19045}.OffersDesktopPicture());
        Assert::IsTrue(slipway::PlatformCapabilities{22000}.OffersDesktopPicture());
    }
};

} // namespace skerry::tests
