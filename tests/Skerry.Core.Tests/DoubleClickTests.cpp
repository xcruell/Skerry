#include <CppUnitTest.h>

#include "Domain/DoubleClick.h"

namespace skerry::tests
{

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;
using namespace std::chrono_literals;

TEST_CLASS(DoubleClickTests)
{
public:
    TEST_METHOD(AShakyMouseStillOpens)
    {
        DoubleClick clicks{500ms};
        const DoubleClick::Time start{};
        Assert::IsFalse(clicks.Press(L"C:\\a", 100, 50, start));
        Assert::IsTrue(clicks.Press(L"C:\\a", 112, 57, start + 400ms));
    }

    TEST_METHOD(AThirdClickDoesNotOpenAgain)
    {
        DoubleClick clicks{500ms};
        const DoubleClick::Time start{};
        Assert::IsFalse(clicks.Press(L"C:\\a", 0, 0, start));
        Assert::IsTrue(clicks.Press(L"C:\\a", 0, 0, start + 100ms));
        Assert::IsFalse(clicks.Press(L"C:\\a", 0, 0, start + 200ms));
    }

    TEST_METHOD(ClicksThatDoNotBelongTogether)
    {
        DoubleClick clicks{500ms};
        const DoubleClick::Time start{};
        Assert::IsFalse(clicks.Press(L"C:\\a", 0, 0, start));
        Assert::IsFalse(clicks.Press(L"C:\\b", 0, 0, start + 100ms));
        Assert::IsFalse(clicks.Press(L"C:\\b", 0, 0, start + 700ms));
        Assert::IsFalse(clicks.Press(L"C:\\b", 300, 0, start + 800ms));
        clicks.Forget();
        Assert::IsFalse(clicks.Press(L"C:\\b", 300, 0, start + 900ms));
    }
};

} // namespace skerry::tests
