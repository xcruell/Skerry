#include "Domain/DoubleClick.h"

#include <cmath>

namespace skerry
{

namespace
{

// Rows are wide. Two clicks on different ends of one are not meant as a double click.
constexpr double LongestDistance = 24;

} // namespace

DoubleClick::DoubleClick(std::chrono::milliseconds longest) noexcept : m_longest{longest} {}

bool DoubleClick::Press(const std::wstring& entry, double x, double y, Time now)
{
    if (m_first && m_first->entry == entry && now - m_first->time <= m_longest &&
        std::hypot(x - m_first->x, y - m_first->y) <= LongestDistance)
    {
        // A third press begins anew.
        m_first.reset();
        return true;
    }
    m_first = {entry, x, y, now};
    return false;
}

void DoubleClick::Forget() noexcept
{
    m_first.reset();
}

} // namespace skerry
