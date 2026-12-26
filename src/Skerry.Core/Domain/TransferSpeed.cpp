#include "TransferSpeed.h"

#include <algorithm>
#include <format>

namespace skerry
{

using namespace std::chrono_literals;

void TransferSpeed::Add(Time time, uint64_t bytes)
{
    constexpr auto Window = 8s;
    m_samples.push_back({time, bytes});
    while (time - m_samples.front().time > Window)
    {
        m_samples.pop_front();
    }
}

void TransferSpeed::Restart()
{
    m_samples.clear();
}

std::optional<double> TransferSpeed::BytesPerSecond() const
{
    constexpr auto Enough = 1s;
    if (m_samples.empty() || m_samples.back().time - m_samples.front().time < Enough)
    {
        return std::nullopt;
    }
    const std::chrono::duration<double> time = m_samples.back().time - m_samples.front().time;
    const uint64_t before = std::min(m_samples.front().bytes, m_samples.back().bytes);
    return static_cast<double>(m_samples.back().bytes - before) / time.count();
}

std::optional<std::chrono::seconds> TransferSpeed::TimeFor(uint64_t bytes) const
{
    const auto speed = BytesPerSecond();
    if (!speed || *speed < 1)
    {
        return std::nullopt;
    }
    constexpr double Longest = 100.0 * 60 * 60;
    return std::chrono::seconds{static_cast<int64_t>(std::min(Longest, static_cast<double>(bytes) / *speed))};
}

std::wstring FormatTimeLeft(std::chrono::seconds time)
{
    // Steps of five seconds or minutes, so that the text does not change all the time.
    if (time < 55s)
    {
        return std::format(L"{} s", (time.count() / 5 + 1) * 5);
    }
    const auto minutes = std::chrono::ceil<std::chrono::minutes>(time).count();
    if (minutes < 60)
    {
        return std::format(L"{} min", minutes);
    }
    const auto rounded = (minutes + 4) / 5 * 5;
    return rounded % 60 == 0 ? std::format(L"{} h", rounded / 60)
                             : std::format(L"{} h {} min", rounded / 60, rounded % 60);
}

} // namespace skerry
