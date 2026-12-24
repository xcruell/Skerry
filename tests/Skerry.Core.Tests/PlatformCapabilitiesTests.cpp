#include <Windows.h>
#include <CppUnitTest.h>

#include "Platform/PlatformCapabilities.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

TEST_CLASS(PlatformCapabilitiesTests)
{
public:
    TEST_METHOD(DetectReportsASupportedWindowsBuild)
    {
        Assert::IsTrue(PlatformCapabilities::Detect().WindowsBuild() >= 19045);
    }

    TEST_METHOD(SystemWindowBorderCanOnlyBeHiddenFromWindows11On)
    {
        Assert::IsFalse(PlatformCapabilities{19045}.CanHideSystemWindowBorder());
        Assert::IsFalse(PlatformCapabilities{21999}.CanHideSystemWindowBorder());
        Assert::IsTrue(PlatformCapabilities{22000}.CanHideSystemWindowBorder());
    }

    TEST_METHOD(WindowCornersAreRoundedBySystemFromWindows11On)
    {
        Assert::IsFalse(PlatformCapabilities{19045}.RoundsWindowCorners());
        Assert::IsTrue(PlatformCapabilities{22000}.RoundsWindowCorners());
    }

    TEST_METHOD(TheDesktopPictureIsOfferedFromWindows11On)
    {
        Assert::IsFalse(PlatformCapabilities{19045}.OffersDesktopPicture());
        Assert::IsTrue(PlatformCapabilities{22000}.OffersDesktopPicture());
    }
};

} // namespace skerry::tests
