#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>

namespace skerry
{

// How fast an operation gets on, and how long it will still take.
class TransferSpeed
{
public:
    using Time = std::chrono::steady_clock::time_point;

    void Add(Time time, uint64_t bytes);
    // After a break, the time before does not count any more.
    void Restart();

    // Of the last seconds, because the speed changes with the files. Empty until enough time has passed.
    [[nodiscard]] std::optional<double> BytesPerSecond() const;
    [[nodiscard]] std::optional<std::chrono::seconds> TimeFor(uint64_t bytes) const;

private:
    struct Sample
    {
        Time time;
        uint64_t bytes;
    };
    std::deque<Sample> m_samples;
};

// For example "20 s", "5 min" or "1 h 10 min". Rounded, because nobody can know it exactly.
[[nodiscard]] std::wstring FormatTimeLeft(std::chrono::seconds time);

} // namespace skerry
