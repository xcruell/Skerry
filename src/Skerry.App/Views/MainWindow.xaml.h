#pragma once

#include "MainWindow.g.h"

#include "Composition/AppServices.h"
#include "Controls/SplitPanes.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/SidebarViewModel.h"
#include "Views/FolderView.xaml.h"
#include "Views/WindowFrame.h"

namespace winrt::Skerry::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    explicit MainWindow(skerry::AppServices& services);

    void InitializeComponent();

private:
    // Pages take the place of the folders, one at a time. They exist only while they are open.
    enum class PageKind
    {
        Settings,
        Hub,
    };

    [[nodiscard]] static skerry::FolderTabs::CreateTab TabCreator(skerry::AppServices& services,
                                                                  com_ptr<skerry::SidebarViewModel> sidebar,
                                                                  com_ptr<skerry::HubViewModel> hub);
    void ConnectParts();
    // Hides what the user does not want to see.
    void ShowParts();
    void ShowSidebarWidth();
    void ConnectViewButton();
    void ConnectPageButton(Microsoft::UI::Xaml::Controls::Button const& button, const wchar_t* name,
                           PageKind page, Windows::System::VirtualKeyModifiers modifiers,
                           Windows::System::VirtualKey key);
    void ConnectPages();

    // Closes the page if it is the one that is open.
    void TogglePage(PageKind kind);
    void ShowPage(PageKind kind);
    void ClosePage();
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Control CreateSettings();
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Control CreateHub();
    // Whether the user went somewhere else since the page was opened.
    [[nodiscard]] bool HasLeftPage() const;

    void ShowTabs();
    void ShowPanes();
    void RemoveClosedViews();
    void RememberTabs();
    // Created when the tab becomes visible for the first time.
    [[nodiscard]] com_ptr<FolderView> ViewOf(const skerry::FolderTabs::Tab& tab);
    [[nodiscard]] com_ptr<FolderView> ActiveView();

    skerry::AppServices& m_services;
    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::CloudFoldersViewModel> m_cloud;
    com_ptr<skerry::HubViewModel> m_hub;
    com_ptr<skerry::FolderTabs> m_tabs;
    event_token m_tabsChanged;
    std::vector<std::pair<skerry::FolderTabs::Tab, com_ptr<FolderView>>> m_views;
    std::optional<skerry::SplitPanes> m_panes;
    struct OpenPage
    {
        PageKind kind;
        // What was open before.
        skerry::FolderTabs::Tab tab;
        std::wstring folder;
        std::wstring search;
        std::wstring notice;
        bool isLoaded;
    };
    std::optional<OpenPage> m_page;
    std::unique_ptr<skerry::WindowFrame> m_frame;
    com_ptr<skerry::DesktopGlass> m_glass;
};

} // namespace winrt::Skerry::implementation
