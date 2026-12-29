#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace skerry
{

// Recognizes double clicks on entries. More patient than WinUI, which gives up as soon as the mouse moves by
// a few pixels between or during the clicks.
class DoubleClick
{
public:
    using Time = std::chrono::steady_clock::time_point;

    // longest is what the user has chosen in Windows.
    explicit DoubleClick(std::chrono::milliseconds longest) noexcept;

    // For every press on an entry, in device-independent pixels. Returns whether it completes a double click.
    [[nodiscard]] bool Press(const std::wstring& entry, double x, double y, Time now);
    // Something else was pressed in between.
    void Forget() noexcept;

private:
    struct FirstPress
    {
        std::wstring entry;
        double x;
        double y;
        Time time;
    };

    std::chrono::milliseconds m_longest;
    std::optional<FirstPress> m_first;
};

} // namespace skerry
