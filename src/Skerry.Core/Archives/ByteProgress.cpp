#include "Archives/ByteProgress.h"

namespace skerry
{

ByteProgress::ByteProgress(const slipway::OperationControl& control, uint64_t allBytes,
                           uint64_t allItems) noexcept
    : m_control{control}, m_progress{.share = 0, .allBytes = allBytes, .allItems = allItems}
{
}

bool ByteProgress::Add(uint64_t bytes)
{
    m_control.WaitWhilePaused();
    m_progress.bytes += bytes;
    if (m_progress.allBytes > 0)
    {
        m_progress.share = static_cast<double>(m_progress.bytes) / static_cast<double>(m_progress.allBytes);
    }
    constexpr std::chrono::milliseconds Pause{100};
    if (const auto now = std::chrono::steady_clock::now(); now - m_lastReport >= Pause)
    {
        m_lastReport = now;
        m_control.Tell(m_progress);
    }
    return !IsCancelled();
}

void ByteProgress::FinishItem() noexcept
{
    ++m_progress.items;
}

bool ByteProgress::IsCancelled() const noexcept
{
    return m_control.IsCancelled();
}

} // namespace skerry
