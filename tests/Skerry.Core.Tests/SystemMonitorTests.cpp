#include <Windows.h>
#include <CppUnitTest.h>

#include "Domain/SystemReading.h"
#include "Platform/SystemMonitor.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

TEST_CLASS(SystemMonitorTests)
{
public:
    TEST_METHOD(UsageIsShort)
    {
        constexpr uint64_t Megabyte = 1024 * 1024;
        Assert::AreEqual(std::wstring{L"128/512 MB"}, FormatUsage(128 * Megabyte, 512 * Megabyte));
        // Without the part that the computer keeps for itself.
        Assert::IsTrue(FormatUsage(8192 * Megabyte, 32690 * Megabyte).ends_with(L"/32 GB"));
        Assert::IsTrue(FormatUsage(1024 * Megabyte, 1536 * Megabyte).ends_with(L"5 GB"));
    }

    TEST_METHOD(ReadsPlausibleValues)
    {
        SystemMonitor monitor;
        const SystemReading first = monitor.Read();
        Assert::IsFalse(first.processor.has_value());
        Assert::IsFalse(first.received.has_value());
        // The clock of the processor advances in steps of about 16 ms.
        Sleep(100);
        const SystemReading second = monitor.Read();
        Assert::IsTrue(second.processor >= 0.0 && second.processor <= 1.0);
        Assert::IsTrue(second.usedMemory > 0 && second.usedMemory < second.memory);
        Assert::IsTrue(second.received >= 0.0 && second.sent >= 0.0);
        Assert::AreEqual(ListGraphicsCards().size(), second.graphics.size());
        for (const auto& graphics : second.graphics)
        {
            Assert::IsTrue(graphics.usage.value_or(0) >= 0 && graphics.usage.value_or(0) <= 1);
            Assert::IsTrue(graphics.temperature.value_or(50) > 0 && graphics.temperature.value_or(50) < 130);
        }
    }

    TEST_METHOD(FindsTheChosenGraphicsCard)
    {
        SystemReading reading;
        Assert::IsNull(reading.FindGraphics(L"a"));
        reading.graphics = {{.name = L"a"}, {.name = L"b"}};
        Assert::AreEqual(std::wstring{L"b"}, reading.FindGraphics(L"b")->name);
        Assert::AreEqual(std::wstring{L"a"}, reading.FindGraphics(L"")->name);
    }

    TEST_METHOD(FormatsRatesAndTemperatures)
    {
        Assert::AreEqual(std::wstring{L"0 kbit/s"}, FormatRate(-1, true));
        Assert::AreEqual(std::wstring{L"0 KB/s"}, FormatRate(20, false));
        Assert::AreEqual(std::wstring{L"512 KB/s"}, FormatRate(512 * 1024, false));
        Assert::AreEqual(std::wstring{L"20 GB/s"}, FormatRate(20.0 * 1024 * 1024 * 1024, false));
        Assert::AreEqual(std::wstring{L"10 MB/s"}, FormatRate(9.99 * 1024 * 1024, false));
        Assert::AreEqual(std::wstring{L"16 Mbit/s"}, FormatRate(2'000'000, true));
        Assert::IsTrue(FormatRate(125'000, true).ends_with(L"0 Mbit/s"));
        Assert::IsTrue(FormatRate(2'000'000, false).ends_with(L"9 MB/s"));
        Assert::AreEqual(std::wstring{L"54 °C"}, FormatTemperature(53.5, false));
        Assert::AreEqual(std::wstring{L"212 °F"}, FormatTemperature(100, true));
    }
};

} // namespace skerry::tests
