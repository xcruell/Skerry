#pragma once

#include "SearchView.g.h"

#include "Composition/ErrorReporter.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

// Searches in the folder of the active tab.
struct SearchView : SearchViewT<SearchView>
{
    // leave moves the focus to the entries of the folder, showResult to the first one that was found.
    SearchView(com_ptr<skerry::FolderTabs> tabs, skerry::ErrorReporter& errors, std::function<void()> leave,
               std::function<void()> showResult);
    ~SearchView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    // Runs an event handler as long as this view exists.
    template <typename Function> auto Guarded(Function function)
    {
        return [weakSelf = get_weak(), function](auto const& sender, auto const& args) {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(L"Suche", [&] { function(*self, sender, args); });
            }
        };
    }

    com_ptr<skerry::FolderTabs> m_tabs;
    skerry::ErrorReporter& m_errors;
    std::function<void()> m_leave;
    std::function<void()> m_showResult;
    event_token m_tabsChanged;
};

} // namespace winrt::Skerry::implementation
