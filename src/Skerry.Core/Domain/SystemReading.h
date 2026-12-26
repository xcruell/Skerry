#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace skerry
{

// What the computer is doing at the moment. Shares go from 0 to 1. Empty values are not available, at the
// first reading also those that need an earlier one.
struct SystemReading
{
    struct Graphics
    {
        std::wstring name;
        std::optional<double> usage;
        std::optional<uint64_t> usedMemory;
        uint64_t memory{};
        // In degrees Celsius.
        std::optional<double> temperature;
    };

    std::optional<double> processor;
    uint64_t usedMemory{};
    uint64_t memory{};
    // The one with the most memory first.
    std::vector<Graphics> graphics;
    // In bytes per second.
    std::optional<double> received;
    std::optional<double> sent;

    // The graphics card with this name, or the first one. Null if there is none.
    [[nodiscard]] const Graphics* FindGraphics(const std::wstring& name) const;
};

// For example "1,5 MB/s" or "12 Mbit/s".
[[nodiscard]] std::wstring FormatRate(double bytesPerSecond, bool usesBits);
// For example "5,4/32 GB".
[[nodiscard]] std::wstring FormatUsage(uint64_t used, uint64_t all);
// For example "54 °C".
[[nodiscard]] std::wstring FormatTemperature(double celsius, bool usesFahrenheit);

} // namespace skerry
