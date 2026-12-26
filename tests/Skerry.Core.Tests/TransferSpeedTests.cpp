#include <CppUnitTest.h>

#include "Domain/TransferSpeed.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::chrono_literals;

namespace skerry::tests
{

TEST_CLASS(TransferSpeedTests)
{
public:
    TEST_METHOD(OnlyTheLastSecondsCount)
    {
        TransferSpeed speed;
        const TransferSpeed::Time start{};
        speed.Add(start, 0);
        Assert::IsFalse(speed.BytesPerSecond().has_value());
        // Fast at first, then 100 bytes per second.
        speed.Add(start + 2s, 100'000);
        Assert::AreEqual(50'000.0, speed.BytesPerSecond().value());
        for (int second = 3; second <= 20; ++second)
        {
            speed.Add(start + std::chrono::seconds{second}, 100'000 + static_cast<uint64_t>(second) * 100);
        }
        Assert::AreEqual(100.0, speed.BytesPerSecond().value());
        Assert::IsTrue(speed.TimeFor(1000) == 10s);
        speed.Restart();
        Assert::IsFalse(speed.TimeFor(1000).has_value());
    }

    TEST_METHOD(AHoldHasNoTimeLeft)
    {
        TransferSpeed speed;
        speed.Add(TransferSpeed::Time{}, 500);
        speed.Add(TransferSpeed::Time{} + 3s, 500);
        Assert::IsFalse(speed.TimeFor(1000).has_value());
    }

    TEST_METHOD(TimeLeftIsRounded)
    {
        Assert::AreEqual(std::wstring{L"5 s"}, FormatTimeLeft(0s));
        Assert::AreEqual(std::wstring{L"45 s"}, FormatTimeLeft(42s));
        Assert::AreEqual(std::wstring{L"1 min"}, FormatTimeLeft(58s));
        Assert::AreEqual(std::wstring{L"3 min"}, FormatTimeLeft(150s));
        Assert::AreEqual(std::wstring{L"1 h"}, FormatTimeLeft(3600s));
        Assert::AreEqual(std::wstring{L"1 h 10 min"}, FormatTimeLeft(3600s + 390s));
    }
};

} // namespace skerry::tests
