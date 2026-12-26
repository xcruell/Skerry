#pragma once

#include "QuickAccessView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "ViewModels/SidebarViewModel.h"

namespace winrt::Skerry::implementation
{

struct QuickAccessView : QuickAccessViewT<QuickAccessView>
{
    QuickAccessView(com_ptr<skerry::SidebarViewModel> sidebar, slipway::ErrorReporter& errors);

    void InitializeComponent();

private:
    enum class List
    {
        None,
        // The folders in Skerry, to arrange and remove them.
        TidyUp,
        // Folders that are pinned only in Windows.
        Import,
    };

    void AddLayouts();
    void ConnectRows();
    void ToggleList(List list);
    void ShowList(List list, skerry::SidebarViewModel::ItemList folders);
    void CloseList();
    // Imports or removes the marked folders.
    void ApplyMarked();
    void UpdateTexts();

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Quick access", std::move(function));
    }

    com_ptr<skerry::SidebarViewModel> m_sidebar;
    slipway::ErrorReporter& m_errors;
    List m_list{List::None};
    skerry::SidebarViewModel::ItemList m_folders{nullptr};
    std::vector<weak_ref<Microsoft::UI::Xaml::Controls::Primitives::ToggleButton>> m_connectedRows;
    // Paths of the folders whose switch is on.
    std::set<std::wstring> m_marked;
};

} // namespace winrt::Skerry::implementation
