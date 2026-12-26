#include "NavigationHistory.h"

#include <utility>

#include <wil/result.h>

namespace skerry
{

NavigationHistory::NavigationHistory(slipway::FolderPath start) : m_folders{std::move(start)} {}

const slipway::FolderPath& NavigationHistory::Current() const noexcept
{
    return m_folders[m_current];
}

bool NavigationHistory::CanGoBack() const noexcept
{
    return m_current > 0;
}

bool NavigationHistory::CanGoForward() const noexcept
{
    return m_current + 1 < m_folders.size();
}

void NavigationHistory::Visit(slipway::FolderPath folder)
{
    if (folder == Current())
    {
        return;
    }
    m_folders.erase(m_folders.begin() + static_cast<std::ptrdiff_t>(m_current) + 1, m_folders.end());
    m_folders.push_back(std::move(folder));
    ++m_current;
}

void NavigationHistory::GoBack()
{
    FAIL_FAST_IF(!CanGoBack());
    --m_current;
}

void NavigationHistory::GoForward()
{
    FAIL_FAST_IF(!CanGoForward());
    ++m_current;
}

} // namespace skerry
