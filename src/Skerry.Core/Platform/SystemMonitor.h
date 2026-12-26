#pragma once

#include <memory>

#include "Domain/SystemReading.h"

namespace skerry
{

// Reads how busy the computer is. Everything comes from Windows and the driver of the graphics card, and
// needs no administrator rights. Takes a few milliseconds, so do not use it on the UI thread. Any thread may
// call it, but only one at a time.
class SystemMonitor
{
public:
    SystemMonitor();
    ~SystemMonitor();
    SystemMonitor(const SystemMonitor&) = delete;
    SystemMonitor& operator=(const SystemMonitor&) = delete;

    // Usage and network describe the time since the last call.
    [[nodiscard]] SystemReading Read();

private:
    struct Sources;
    std::unique_ptr<Sources> m_sources;
};

// Their names, the one with the most memory first.
[[nodiscard]] std::vector<std::wstring> ListGraphicsCards();

} // namespace skerry
