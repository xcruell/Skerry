#pragma once

#include <winrt/Slipway.h>

#include "MainWindow.g.h"

#include "Composition/AppServices.h"
#include "Slipway/Commands/WindowCommands.h"
#include "Slipway/Controls/SplitPanes.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/SidebarViewModel.h"
#include "Views/FolderView.xaml.h"
#include "Views/HubView.xaml.h"
#include "Slipway/Window/WindowFrame.h"

namespace winrt::Skerry::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    // What a window takes over from the one that it replaces.
    struct Takeover
    {
        skerry::OpenTabs tabs;
        slipway::WindowPlace place;
        // Runs when the new window is visible.
        std::function<void()> arrived;
    };

    // changeLanguage runs after the user has chosen another one.
    MainWindow(skerry::AppServices& services, std::function<void()> changeLanguage,
               std::optional<Takeover> takeover);

    void InitializeComponent();

    // Another window continues where this one is. Afterwards, this one only has to be closed.
    [[nodiscard]] Takeover HandOver(std::function<void()> arrived);

private:
    // Pages take the place of the folders, one at a time. They exist only while they are open.
    enum class PageKind
    {
        Settings,
        Hub,
        BulkRename,
    };

    [[nodiscard]] static skerry::FolderTabs::CreateTab TabCreator(skerry::AppServices& services,
                                                                  com_ptr<skerry::SidebarViewModel> sidebar,
                                                                  com_ptr<skerry::HubViewModel> hub);
    void ConnectParts();
    void ShowFirstContent();
    // Asks first if files are still being changed.
    [[nodiscard]] bool MayClose();
    void Finish();
    // Hides what the user does not want to see.
    void ShowParts();
    void ShowSidebarWidth();
    void ConnectViewButton();
    void ConnectBulkRenameButton();
    void AddCommands();
    // Those of the window and of the active tab.
    [[nodiscard]] std::vector<slipway::Command> AllCommands() const;
    void SearchCommands();

    // Closes the page if it is the one that is open.
    void TogglePage(PageKind kind);
    void ShowPage(PageKind kind);
    void ClosePage();
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Control CreateSettings();
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Control CreateBulkRename();
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Control CreateHub();
    // The hub while the user is editing it. Null at all other times.
    [[nodiscard]] com_ptr<HubView> EditedHub();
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
    std::function<void()> m_changeLanguage;
    // Only until the window is set up.
    std::optional<Takeover> m_takeover;
    bool m_isReplaced{false};
    // The user has agreed to cancel what is running.
    bool m_isClosingAnyway{false};
    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::CloudFoldersViewModel> m_cloud;
    com_ptr<skerry::HubViewModel> m_hub;
    com_ptr<skerry::FolderTabs> m_tabs;
    event_token m_tabsChanged;
    event_token m_lookAsked;
    event_token m_propertiesAsked;
    event_token m_partsChanged;
    event_token m_viewOptionsChanged;
    std::vector<std::pair<skerry::FolderTabs::Tab, com_ptr<FolderView>>> m_views;
    std::optional<slipway::SplitPanes> m_panes;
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
    std::unique_ptr<slipway::WindowCommands> m_commands;
    std::unique_ptr<slipway::WindowFrame> m_frame;
    com_ptr<slipway::DesktopGlass> m_glass;
};

} // namespace winrt::Skerry::implementation
