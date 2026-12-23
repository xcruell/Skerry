#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Platform/KnownFolders.h"
#include "Views/AppearanceView.xaml.h"
#include "Views/FolderView.xaml.h"
#include "Views/SearchView.xaml.h"
#include "Views/SidebarView.xaml.h"
#include "Views/TabStripView.xaml.h"

namespace winrt::Skerry::implementation
{

MainWindow::MainWindow(skerry::AppServices& services)
    : m_services{services}, m_sidebar{make_self<skerry::SidebarViewModel>(
                                services.quickAccess, services.icons, services.settings, services.errors)},
      m_tabs{make_self<skerry::FolderTabs>(
          TabCreator(services, m_sidebar),
          skerry::FolderPath::Parse(skerry::UserDirectory().wstring()).Value(), services.errors)}
{
}

skerry::FolderTabs::CreateTab MainWindow::TabCreator(skerry::AppServices& services,
                                                     com_ptr<skerry::SidebarViewModel> sidebar)
{
    return [&services, sidebar = std::move(sidebar), undo = std::make_shared<skerry::UndoHistory>()](
               skerry::FolderTabs& tabs, skerry::FolderPath start) {
        auto tab = std::make_shared<skerry::FolderTab>();
        tab->folder = make_self<skerry::FolderViewModel>(std::move(start), services.directoryReader,
                                                         services.thumbnails, services.fileLauncher,
                                                         services.icons, services.errors);
        tab->files = make_self<skerry::FileOperationsViewModel>(tab->folder, services.fileOperations,
                                                                services.clipboard, undo, services.errors);
        tab->commands = std::make_unique<skerry::CommandRegistry>(
            tab->folder, tab->files, services.viewOptions, tabs,
            skerry::TargetActions{tab->folder, sidebar, tabs, services.fileLauncher, services.classicMenu});
        return tab;
    };
}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    m_frame = std::make_unique<skerry::WindowFrame>(*this, WindowSurface(), TitleBarView(),
                                                    m_services.platform, m_services.errors);
    const auto withActiveView = [weakWindow = get_weak()](void (FolderView::*action)()) {
        return [weakWindow, action] {
            if (const auto self = weakWindow.get())
            {
                ((*self->ActiveView()).*action)();
            }
        };
    };
    TitleBarView().Center(make<SearchView>(m_tabs, m_services.errors, withActiveView(&FolderView::FocusItems),
                                           withActiveView(&FolderView::FocusFirstItem)));
    TabStripHost().Child(make<TabStripView>(m_tabs, m_services.icons, m_services.errors));
    SidebarHost().Child(make<SidebarView>(m_sidebar, m_tabs, m_services.icons, m_services.errors));

    m_services.themes.Connect(WindowSurface());
    AppearanceIcon().Source(m_services.icons.Get(skerry::Icon::Appearance));
    AppearanceFlyout().Content(make<AppearanceView>(m_services.themes, m_services.errors));

    // Drives and pinned folders may have changed while another program was in front.
    Activated([weakWindow = get_weak()](auto&&, Microsoft::UI::Xaml::WindowActivatedEventArgs const& args) {
        const auto self = weakWindow.get();
        if (self && args.WindowActivationState() != Microsoft::UI::Xaml::WindowActivationState::Deactivated)
        {
            self->m_services.errors.Guard(L"Seitenleiste", [&] { self->m_sidebar->Refresh(); });
        }
    });

    Closed([weakWindow = get_weak()](auto&&, auto&&) {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Einstellungen", [&] { self->m_services.settings.SaveNow(); });
        }
    });

    m_tabs->Changed([weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Hauptfenster", [&] { self->ShowTabs(); });
        }
    });
    ShowTabs();
}

void MainWindow::ShowTabs()
{
    TabStripHost().Visibility(m_tabs->HasSeveral() ? Microsoft::UI::Xaml::Visibility::Visible
                                                   : Microsoft::UI::Xaml::Visibility::Collapsed);
    if (m_shownTab != m_tabs->Active())
    {
        ShowActiveTab();
    }
    std::erase_if(m_views, [&](const auto& entry) {
        const bool isClosed = std::ranges::find(m_tabs->All(), entry.first) == m_tabs->All().end();
        uint32_t index = 0;
        if (isClosed && ContentHost().Children().IndexOf(*entry.second, index))
        {
            ContentHost().Children().RemoveAt(index);
        }
        return isClosed;
    });
    // Shown in the taskbar and by Alt+Tab.
    const skerry::FolderPath& folder = m_shownTab->folder->Folder();
    Title(folder.Name());
    m_sidebar->ShowCurrentFolder(folder.Text());
}

void MainWindow::ShowActiveTab()
{
    if (m_shownTab)
    {
        ActiveView()->IsActive(false);
    }
    m_shownTab = m_tabs->Active();
    if (std::ranges::find(m_views, m_shownTab, &decltype(m_views)::value_type::first) == m_views.end())
    {
        const auto view =
            make_self<FolderView>(m_shownTab, m_services.viewOptions, m_services.icons, m_services.errors);
        ContentHost().Children().Append(*view);
        m_views.emplace_back(m_shownTab, view);
    }
    ActiveView()->IsActive(true);
}

com_ptr<FolderView> MainWindow::ActiveView() const
{
    return std::ranges::find(m_views, m_shownTab, &decltype(m_views)::value_type::first)->second;
}

} // namespace winrt::Skerry::implementation
