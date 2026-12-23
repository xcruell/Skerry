#pragma once

#include "MainWindow.g.h"

#include "Composition/AppServices.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/SidebarViewModel.h"
#include "Views/FolderView.xaml.h"
#include "Views/WindowFrame.h"

namespace winrt::Skerry::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    explicit MainWindow(skerry::AppServices& services);

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    [[nodiscard]] static skerry::FolderTabs::CreateTab TabCreator(skerry::AppServices& services,
                                                                  com_ptr<skerry::SidebarViewModel> sidebar);
    void ShowTabs();
    void ShowActiveTab();
    [[nodiscard]] com_ptr<FolderView> ActiveView() const;

    skerry::AppServices& m_services;
    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::FolderTabs> m_tabs;
    // Created when the tab becomes active for the first time.
    std::vector<std::pair<skerry::FolderTabs::Tab, com_ptr<FolderView>>> m_views;
    // The tab that is on the screen.
    skerry::FolderTabs::Tab m_shownTab;
    std::unique_ptr<skerry::WindowFrame> m_frame;
};

} // namespace winrt::Skerry::implementation
