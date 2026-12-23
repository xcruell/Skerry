#pragma once

#include "ViewModels/CommandRegistry.h"

namespace skerry
{

// A folder with its own history, selection and search.
struct FolderTab
{
    winrt::com_ptr<FolderViewModel> folder;
    winrt::com_ptr<FileOperationsViewModel> files;
    std::unique_ptr<const CommandRegistry> commands;
};

// The open tabs of a window. There is always at least one. Use it only on the UI thread. Derives from
// implements to get weak references, because the tabs may outlive it for a moment.
class FolderTabs : public winrt::implements<FolderTabs, winrt::Windows::Foundation::IInspectable>
{
public:
    using Tab = std::shared_ptr<const FolderTab>;
    using CreateTab = std::function<Tab(FolderTabs& tabs, FolderPath folder)>;
    using ChangedHandler = winrt::delegate<>;

    // home is the folder of the first tab, and of every new one.
    FolderTabs(CreateTab create, FolderPath home, ErrorReporter& errors);

    [[nodiscard]] const std::vector<Tab>& All() const noexcept;
    [[nodiscard]] const Tab& Active() const noexcept;
    [[nodiscard]] bool HasSeveral() const noexcept;

    // Opens a tab and shows it.
    void OpenHome();
    // Opens a tab, but stays at the active one.
    void OpenInBackground(const std::wstring& folder);
    void Activate(const Tab& tab);
    void ActivateNext();
    void ActivatePrevious();
    // The last tab cannot be closed.
    void Close(Tab tab);
    void CloseActive();

    // Another tab is active, tabs were opened or closed, or the folder of a tab has changed.
    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    [[nodiscard]] Tab Add(FolderPath folder);
    void ActivateNeighbor(size_t distance);

    CreateTab m_create;
    FolderPath m_home;
    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    std::vector<Tab> m_tabs;
    Tab m_active;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
