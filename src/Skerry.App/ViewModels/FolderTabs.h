#pragma once

#include "Slipway.Core/Domain/TabList.h"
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
    using CreateTab = std::function<Tab(FolderTabs& tabs, slipway::FolderPath folder)>;
    using ChangedHandler = winrt::delegate<>;

    // home is the folder of every new tab, and of the first one if previous is empty.
    FolderTabs(CreateTab create, slipway::FolderPath home, const OpenTabs& previous,
               slipway::ErrorReporter& errors);

    [[nodiscard]] const std::vector<Tab>& All() const noexcept;
    [[nodiscard]] const Tab& Active() const noexcept;
    [[nodiscard]] bool HasSeveral() const noexcept;
    // The tab that is shown next to the active one. Null if the view is not split.
    [[nodiscard]] const Tab& Beside() const noexcept;
    // False also if the view is not split.
    [[nodiscard]] bool IsActiveOnRight() const noexcept;
    // For the constructor at the next start.
    [[nodiscard]] OpenTabs Remember() const;

    void OpenHome();
    // Opens the folder of the tab once more.
    void Duplicate(const Tab& tab);
    // Opens a tab, but stays at the active one.
    void OpenInBackground(const std::wstring& folder);
    void Activate(const Tab& tab);
    void ActivateNext();
    void ActivatePrevious();
    static constexpr size_t Last = slipway::TabList<Tab>::Last;
    // Last always means the last one. Does nothing if there are not that many.
    void ActivateAt(size_t index);
    // place counts without the tab itself.
    void Move(size_t tab, size_t place);
    // The last tab cannot be closed.
    void Close(const Tab& tab);
    void CloseActive();
    void CloseOthers(const Tab& tab);
    void CloseToTheRight(const Tab& tab);
    // The one that was closed last, of those since the start.
    void ReopenClosed();
    [[nodiscard]] bool CanReopen() const noexcept;

    // Shows another tab next to the active one, or only the active one again.
    void ToggleSplit();
    // Shows this one on the other side.
    void ShowBeside(const Tab& tab);
    // Shows the folder on the other side.
    void OpenBeside(const std::wstring& folder);
    void ActivateBeside();

    // Shows the home folder in all tabs that show something on this drive, because Windows cannot separate a
    // drive that is still being watched.
    void LeaveDrive(const std::wstring& root);

    // Another tab is active, tabs were opened or closed, or the folder of a tab has changed.
    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    [[nodiscard]] Tab Add(slipway::FolderPath folder);
    void EndSplit() noexcept;
    // Empty if it cannot be the path of a folder. The user has been told then.
    [[nodiscard]] std::optional<slipway::FolderPath> ParseOrTell(const std::wstring& folder) const;

    CreateTab m_create;
    slipway::FolderPath m_home;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    slipway::TabList<Tab> m_tabs;
    Tab m_beside;
    bool m_isActiveOnRight{};
    std::vector<slipway::FolderPath> m_closed;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
