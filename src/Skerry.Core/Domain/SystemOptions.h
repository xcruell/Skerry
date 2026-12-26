#pragma once

#include <array>
#include <string>
#include <vector>

namespace skerry
{

// What the system widget can show.
enum class SystemValue
{
    Processor,
    Memory,
    Graphics,
    GraphicsMemory,
    GraphicsTemperature,
    Network,
};

// In their usual order.
inline constexpr std::array AllSystemValues{
    SystemValue::Processor,           SystemValue::Memory, SystemValue::Graphics, SystemValue::GraphicsMemory,
    SystemValue::GraphicsTemperature, SystemValue::Network};

enum class SystemDisplay
{
    Bars,
    // The last minute or longer.
    Curves,
    Numbers,
};

// How the user wants a system widget.
struct SystemOptions
{
    static constexpr double Fastest = 0.5;
    static constexpr double Slowest = 60;

    // From top to bottom.
    std::vector<SystemValue> values{SystemValue::Processor, SystemValue::Memory, SystemValue::Graphics,
                                    SystemValue::GraphicsTemperature, SystemValue::Network};
    SystemDisplay display{SystemDisplay::Bars};
    // Seconds from one update to the next.
    double interval{1};
    bool hasTitle{true};
    // Mbit/s instead of MB/s.
    bool usesBits{};
    bool usesFahrenheit{};
    // The name of a graphics card. Empty or unknown: the one with the most memory.
    std::wstring graphicsCard;

    [[nodiscard]] bool operator==(const SystemOptions&) const = default;
};

} // namespace skerry
