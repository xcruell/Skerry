#include "pch.h"
#include "ViewModels/FolderTabs.h"

#include "Composition/UiThread.h"

namespace skerry
{

FolderTabs::FolderTabs(CreateTab create, FolderPath home, const OpenTabs& previous, ErrorReporter& errors)
    : m_create{std::move(create)}, m_home{std::move(home)}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()}
{
    for (size_t index = 0; index < previous.folders.size(); ++index)
    {
        // The settings file may contain anything.
        auto folder = FolderPath::Parse(previous.folders[index]);
        if (!folder.HasValue())
        {
            continue;
        }
        const Tab tab = Add(std::move(folder).Value());
        if (index == previous.active)
        {
            m_active = tab;
        }
        else if (index == previous.beside)
        {
            m_beside = tab;
        }
    }
    if (!m_active)
    {
        m_active = m_tabs.empty() ? Add(m_home) : m_tabs.front();
    }
    if (m_beside == m_active)
    {
        m_beside.reset();
    }
    m_isActiveOnRight = m_beside && previous.isActiveOnRight;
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

const FolderTabs::Tab& FolderTabs::Beside() const noexcept
{
    return m_beside;
}

bool FolderTabs::IsActiveOnRight() const noexcept
{
    return m_isActiveOnRight;
}

OpenTabs FolderTabs::Remember() const
{
    OpenTabs open;
    for (const Tab& tab : m_tabs)
    {
        if (tab == m_active)
        {
            open.active = open.folders.size();
        }
        else if (tab == m_beside)
        {
            open.beside = open.folders.size();
        }
        open.folders.push_back(tab->folder->Folder().Text());
    }
    open.isActiveOnRight = m_isActiveOnRight;
    return open;
}

void FolderTabs::OpenHome()
{
    Activate(Add(m_home));
}

std::optional<FolderPath> FolderTabs::ParseOrTell(const std::wstring& folder) const
{
    auto path = FolderPath::Parse(folder);
    if (!path.HasValue())
    {
        m_active->folder->ShowNotice(path.Error().Message());
        return std::nullopt;
    }
    return std::move(path).Value();
}

void FolderTabs::OpenInBackground(const std::wstring& folder)
{
    if (auto path = ParseOrTell(folder))
    {
        static_cast<void>(Add(std::move(*path)));
        m_changed();
    }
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
    if (tab == m_beside)
    {
        // Both stay where they are.
        std::swap(m_active, m_beside);
        m_isActiveOnRight = !m_isActiveOnRight;
    }
    else
    {
        m_active = tab;
    }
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

void FolderTabs::ActivateAt(size_t index)
{
    const size_t wanted = index == Last ? m_tabs.size() - 1 : index;
    if (wanted < m_tabs.size())
    {
        // A copy, because tabs may change places meanwhile.
        const Tab tab = m_tabs[wanted];
        Activate(tab);
    }
}

void FolderTabs::ActivateNeighbor(size_t distance)
{
    Activate(Neighbor(distance));
}

FolderTabs::Tab FolderTabs::Neighbor(size_t distance) const
{
    const auto active = std::ranges::find(m_tabs, m_active) - m_tabs.begin();
    return m_tabs[(static_cast<size_t>(active) + distance) % m_tabs.size()];
}

void FolderTabs::ToggleSplit()
{
    if (m_beside)
    {
        EndSplit();
    }
    else
    {
        m_beside = HasSeveral() ? Neighbor(1) : Add(m_active->folder->Folder());
    }
    m_changed();
}

void FolderTabs::OpenBeside(const std::wstring& folder)
{
    if (m_beside)
    {
        m_beside->folder->GoTo(folder);
    }
    else if (auto path = ParseOrTell(folder))
    {
        m_beside = Add(std::move(*path));
        m_changed();
    }
}

void FolderTabs::ActivateBeside()
{
    // A copy, because Activate changes the member.
    if (const Tab beside = m_beside)
    {
        Activate(beside);
    }
}

void FolderTabs::EndSplit() noexcept
{
    m_beside.reset();
    m_isActiveOnRight = false;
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
    m_closed.push_back(tab->folder->Folder());
    if (m_active == tab)
    {
        m_active = m_beside ? m_beside : m_tabs[std::min(index, m_tabs.size() - 1)];
        EndSplit();
    }
    else if (m_beside == tab)
    {
        EndSplit();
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

void FolderTabs::ReopenClosed()
{
    FolderPath folder = std::move(m_closed.back());
    m_closed.pop_back();
    Activate(Add(std::move(folder)));
}

bool FolderTabs::CanReopen() const noexcept
{
    return !m_closed.empty();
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
