#include "SystemReading.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

#include <Windows.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

// With the decimal separator of the user.
std::wstring FormatNumber(double value, int decimals)
{
    std::wstring number = std::format(L"{:.{}f}", value, decimals);
    if (const size_t point = number.find(L'.'); point != std::wstring::npos)
    {
        std::array<wchar_t, 4> separator{};
        THROW_LAST_ERROR_IF(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, separator.data(),
                                            static_cast<int>(separator.size())) == 0);
        number.replace(point, 1, separator.data());
    }
    return number;
}

} // namespace

const SystemReading::Graphics* SystemReading::FindGraphics(const std::wstring& name) const
{
    const auto wanted = std::ranges::find(graphics, name, &Graphics::name);
    return wanted != graphics.end() ? &*wanted : graphics.empty() ? nullptr : &graphics.front();
}

std::wstring FormatRate(double bytesPerSecond, bool usesBits)
{
    // Not smaller, because a few bytes interest nobody, and the text has little space.
    constexpr std::array ByteUnits{L"KB/s", L"MB/s", L"GB/s"};
    constexpr std::array BitUnits{L"kbit/s", L"Mbit/s", L"Gbit/s"};
    const auto& units = usesBits ? BitUnits : ByteUnits;
    const double step = usesBits ? 1000 : 1024;
    double rate = std::max(0.0, bytesPerSecond) * (usesBits ? 8 : 1) / step;
    size_t unit = 0;
    while (rate >= step && unit + 1 < units.size())
    {
        rate /= step;
        ++unit;
    }
    // Two digits are enough.
    const std::wstring number = FormatNumber(rate, rate >= 0.05 && rate < 9.95 ? 1 : 0);
    return std::format(L"{} {}", number, units[unit]);
}

std::wstring FormatUsage(uint64_t used, uint64_t all)
{
    constexpr double Megabyte = 1024.0 * 1024;
    constexpr double Gigabyte = Megabyte * 1024;
    const bool isSmall = static_cast<double>(all) < Gigabyte;
    const double unit = isSmall ? Megabyte : Gigabyte;
    const double total = static_cast<double>(all) / unit;
    // Computer and graphics card keep a little for themselves, so 6 GB would otherwise be 5.8 GB.
    const bool isAlmostWhole = std::abs(total - std::round(total)) < 0.25;
    return std::format(L"{}/{} {}", FormatNumber(static_cast<double>(used) / unit, isSmall ? 0 : 1),
                       FormatNumber(total, isSmall || isAlmostWhole ? 0 : 1), isSmall ? L"MB" : L"GB");
}

std::wstring FormatTemperature(double celsius, bool usesFahrenheit)
{
    return usesFahrenheit ? std::format(L"{} °F", std::lround(celsius * 9 / 5 + 32))
                          : std::format(L"{} °C", std::lround(celsius));
}

} // namespace skerry
