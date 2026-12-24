#include "pch.h"
#include "ViewModels/FolderTabs.h"

#include "Composition/UiThread.h"

namespace skerry
{

FolderTabs::FolderTabs(CreateTab create, FolderPath home, ErrorReporter& errors)
    : m_create{std::move(create)}, m_home{std::move(home)}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()}
{
    m_active = Add(m_home);
}

const std::vector<FolderTabs::Tab>& FolderTabs::All() const noexcept
{
    return m_tabs;
}

const FolderTabs::Tab& FolderTabs::Active() const noexcept
{
    return m_active;
}

bool FolderTabs::HasSeveral() const noexcept
{
    return m_tabs.size() > 1;
}

void FolderTabs::OpenHome()
{
    Activate(Add(m_home));
}

void FolderTabs::OpenInBackground(const std::wstring& folder)
{
    auto path = FolderPath::Parse(folder);
    if (!path.HasValue())
    {
        m_active->folder->ShowNotice(path.Error().Message());
        return;
    }
    static_cast<void>(Add(std::move(path).Value()));
    m_changed();
}

FolderTabs::Tab FolderTabs::Add(FolderPath folder)
{
    Tab tab = m_create(*this, std::move(folder));
    tab->folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Tabs", [&] { self->m_changed(); });
        }
    });
    m_tabs.push_back(tab);
    return tab;
}

void FolderTabs::Activate(const Tab& tab)
{
    m_active = tab;
    m_changed();
}

void FolderTabs::ActivateNext()
{
    ActivateNeighbor(1);
}

void FolderTabs::ActivatePrevious()
{
    ActivateNeighbor(m_tabs.size() - 1);
}

void FolderTabs::ActivateNeighbor(size_t distance)
{
    const auto active = std::ranges::find(m_tabs, m_active) - m_tabs.begin();
    Activate(m_tabs[(static_cast<size_t>(active) + distance) % m_tabs.size()]);
}

void FolderTabs::Close(Tab tab)
{
    const auto found = std::ranges::find(m_tabs, tab);
    if (!HasSeveral() || found == m_tabs.end())
    {
        return;
    }
    const auto index = static_cast<size_t>(found - m_tabs.begin());
    m_tabs.erase(found);
    if (m_active == tab)
    {
        m_active = m_tabs[std::min(index, m_tabs.size() - 1)];
    }
    m_changed();
    // One of its own commands may be closing the tab, so it has to exist until that has returned. False only
    // if the window is closing, which destroys the tab as well.
    PostToUiThread(m_dispatcher, [closed = std::move(tab)] {});
}

void FolderTabs::CloseActive()
{
    Close(m_active);
}

winrt::event_token FolderTabs::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void FolderTabs::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
