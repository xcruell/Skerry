#include "pch.h"
#include "ViewModels/FolderTabs.h"

#include "Slipway/Composition/UiThread.h"

namespace skerry
{

FolderTabs::FolderTabs(CreateTab create, slipway::FolderPath home, const OpenTabs& previous,
                       slipway::ErrorReporter& errors)
    : m_create{std::move(create)}, m_home{std::move(home)}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()}
{
    for (size_t index = 0; index < previous.folders.size(); ++index)
    {
        // The settings file may contain anything.
        auto folder = slipway::FolderPath::Parse(previous.folders[index]);
        if (!folder.HasValue())
        {
            continue;
        }
        const Tab tab = Add(std::move(folder).Value());
        if (index == previous.active)
        {
            m_tabs.Activate(tab);
        }
        else if (index == previous.beside)
        {
            m_beside = tab;
        }
    }
    if (m_tabs.All().empty())
    {
        static_cast<void>(Add(m_home));
    }
    if (m_beside == Active())
    {
        m_beside.reset();
    }
    m_isActiveOnRight = m_beside && previous.isActiveOnRight;
}

const std::vector<FolderTabs::Tab>& FolderTabs::All() const noexcept
{
    return m_tabs.All();
}

const FolderTabs::Tab& FolderTabs::Active() const noexcept
{
    return m_tabs.Active();
}

bool FolderTabs::HasSeveral() const noexcept
{
    return m_tabs.HasSeveral();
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
    for (const Tab& tab : m_tabs.All())
    {
        if (tab == Active())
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

void FolderTabs::Duplicate(const Tab& tab)
{
    Activate(Add(tab->folder->Folder()));
}

std::optional<slipway::FolderPath> FolderTabs::ParseOrTell(const std::wstring& folder) const
{
    auto path = slipway::FolderPath::Parse(folder);
    if (!path.HasValue())
    {
        Active()->folder->ShowNotice(path.Error().Message());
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

FolderTabs::Tab FolderTabs::Add(slipway::FolderPath folder)
{
    Tab tab = m_create(*this, std::move(folder));
    tab->folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Tabs", [&] { self->m_changed(); });
        }
    });
    m_tabs.Add(tab);
    return tab;
}

void FolderTabs::LeaveDrive(const std::wstring& root)
{
    // A copy, because the tabs report the change.
    for (const Tab& tab : std::vector<Tab>{m_tabs.All()})
    {
        if (slipway::IsInside(tab->folder->Folder().Text(), root))
        {
            // Ends watching at once, not only after the home folder was read.
            tab->folder->Pause();
            tab->folder->GoTo(m_home);
            if (tab == Active() || tab == m_beside)
            {
                tab->folder->Resume();
            }
        }
    }
}

void FolderTabs::Activate(const Tab& tab)
{
    // A copy, because tab may be the member that changes.
    const Tab wanted = tab;
    if (wanted == m_beside)
    {
        // Both stay where they are.
        m_beside = Active();
        m_isActiveOnRight = !m_isActiveOnRight;
    }
    m_tabs.Activate(wanted);
    m_changed();
}

void FolderTabs::ActivateNext()
{
    Activate(m_tabs.Next());
}

void FolderTabs::ActivatePrevious()
{
    Activate(m_tabs.Previous());
}

void FolderTabs::ActivateAt(size_t index)
{
    if (const auto tab = m_tabs.At(index))
    {
        Activate(*tab);
    }
}

void FolderTabs::Move(size_t tab, size_t place)
{
    m_tabs.Move(tab, place);
    m_changed();
}

void FolderTabs::ToggleSplit()
{
    if (m_beside)
    {
        EndSplit();
    }
    else
    {
        m_beside = HasSeveral() ? m_tabs.Next() : Add(Active()->folder->Folder());
    }
    m_changed();
}

void FolderTabs::ShowBeside(const Tab& tab)
{
    // The active one is visible anyway, so it gets a neighbor.
    if (tab != Active())
    {
        m_beside = tab;
        m_changed();
    }
    else if (!m_beside)
    {
        ToggleSplit();
    }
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
    if (m_beside)
    {
        Activate(m_beside);
    }
}

void FolderTabs::EndSplit() noexcept
{
    m_beside.reset();
    m_isActiveOnRight = false;
}

void FolderTabs::Close(const Tab& wanted)
{
    // A copy, because it may be one of the members that change.
    Tab tab = wanted;
    const bool isActive = tab == Active();
    if (!HasSeveral() || !m_tabs.Remove(tab))
    {
        return;
    }
    m_closed.push_back(tab->folder->Folder());
    if (isActive && m_beside)
    {
        m_tabs.Activate(m_beside);
    }
    if (isActive || m_beside == tab)
    {
        EndSplit();
    }
    m_changed();
    // One of its own commands may be closing the tab, so it has to exist until that has returned. False only
    // if the window is closing, which destroys the tab as well.
    slipway::PostToUiThread(m_dispatcher, [closed = std::move(tab)] {});
}

void FolderTabs::CloseActive()
{
    Close(Active());
}

void FolderTabs::CloseOthers(const Tab& tab)
{
    // Copies, because closing changes the tabs.
    const Tab kept = tab;
    const std::vector<Tab> all = All();
    for (const Tab& other : all)
    {
        if (other != kept)
        {
            Close(other);
        }
    }
}

void FolderTabs::CloseToTheRight(const Tab& tab)
{
    const std::vector<Tab> all = All();
    const auto place = std::ranges::find(all, tab);
    for (auto other = place == all.end() ? place : place + 1; other != all.end(); ++other)
    {
        Close(*other);
    }
}

void FolderTabs::ReopenClosed()
{
    slipway::FolderPath folder = std::move(m_closed.back());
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
