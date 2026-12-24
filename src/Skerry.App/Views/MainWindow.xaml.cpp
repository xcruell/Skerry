#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Language/Language.h"
#include "Platform/KnownFolders.h"
#include "ViewModels/ShortcutText.h"
#include "Views/FolderView.xaml.h"
#include "Views/SearchView.xaml.h"
#include "Views/SettingsView.xaml.h"
#include "Views/SidebarView.xaml.h"
#include "Views/TabStripView.xaml.h"
#include "Views/ViewOptionsView.xaml.h"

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
    const auto search =
        make_self<SearchView>(m_tabs, m_services.errors, withActiveView(&FolderView::FocusItems),
                              withActiveView(&FolderView::FocusFirstItem));
    SearchHost().Child(*search);
    HeaderContent().SizeChanged(m_services.errors.Handler(
        search->get_weak(), L"Search",
        [](SearchView& view, auto&&, Microsoft::UI::Xaml::SizeChangedEventArgs const& args) {
            view.AvailableWidth(args.NewSize().Width);
        }));
    TabStripHost().Child(make<TabStripView>(m_tabs, m_services.icons, m_services.errors));
    SidebarHost().Child(make<SidebarView>(m_sidebar, m_tabs, m_services.menuOptions, m_services.scrolling,
                                          m_services.icons, m_services.errors));

    m_services.themes.Connect(WindowSurface());
    ConnectViewButton();
    ConnectSettings();

    // Drives and pinned folders may have changed while another program was in front.
    Activated([weakWindow = get_weak()](auto&&, Microsoft::UI::Xaml::WindowActivatedEventArgs const& args) {
        const auto self = weakWindow.get();
        if (self && args.WindowActivationState() != Microsoft::UI::Xaml::WindowActivationState::Deactivated)
        {
            self->m_services.errors.Guard(L"Sidebar", [&] { self->m_sidebar->Refresh(); });
        }
    });

    Closed([weakWindow = get_weak()](auto&&, auto&&) {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Settings", [&] { self->m_services.settings.SaveNow(); });
        }
    });

    m_tabs->Changed([weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Main window", [&] { self->ShowTabs(); });
        }
    });
    ShowTabs();
}

void MainWindow::ConnectViewButton()
{
    const wchar_t* const name = skerry::CurrentTexts().view();
    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(ViewButton(), name);
    Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(ViewButton(), box_value(hstring{name}));
    ViewIcon().Source(m_services.icons.Get(skerry::Icon::View));
    // Belongs to the tab that is active at this moment, and must not keep it alive any longer.
    ViewFlyout().Opening(m_services.errors.Handler(get_weak(), L"View", [](MainWindow& self, auto&&, auto&&) {
        self.ViewFlyout().Content(
            make<ViewOptionsView>(self.m_services.viewOptions, self.m_shownTab, self.m_services.errors));
    }));
    ViewFlyout().Closed(m_services.errors.Handler(
        get_weak(), L"View", [](MainWindow& self, auto&&, auto&&) { self.ViewFlyout().Content(nullptr); }));
}

void MainWindow::ConnectSettings()
{
    SettingsIcon().Source(m_services.icons.Get(skerry::Icon::Settings));
    constexpr auto Comma = static_cast<Windows::System::VirtualKey>(VK_OEM_COMMA);
    constexpr auto Control = Windows::System::VirtualKeyModifiers::Control;
    const wchar_t* const name = skerry::CurrentTexts().settings();
    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(SettingsButton(), name);
    Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(
        SettingsButton(), box_value(std::format(L"{} ({})", name, skerry::DescribeKeys(Control, Comma))));
    SettingsButton().Click([weakWindow = get_weak()](auto&&, auto&&) {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Settings", [&] {
                if (self->m_placeBeforeSettings)
                {
                    self->CloseSettings();
                }
                else
                {
                    self->ShowSettings();
                }
            });
        }
    });
    // Presses the button.
    Microsoft::UI::Xaml::Input::KeyboardAccelerator accelerator;
    accelerator.Key(Comma);
    accelerator.Modifiers(Control);
    SettingsButton().KeyboardAccelerators().Append(accelerator);
}

void MainWindow::ShowSettings()
{
    const auto& folder = m_shownTab->folder;
    m_placeBeforeSettings = Place{folder->Folder().Text(), folder->Search(), folder->Notice(),
                                  folder->State() != skerry::FolderState::Loading};
    // Its shortcuts must not work on files that nobody sees.
    ActiveView()->IsActive(false);
    ViewButton().IsEnabled(false);
    TabStripHost().Visibility(Microsoft::UI::Xaml::Visibility::Collapsed);
    const auto withWindow = [weakWindow = get_weak()](auto action) {
        return [weakWindow, action](auto&&... args) {
            if (const auto self = weakWindow.get())
            {
                action(*self, std::forward<decltype(args)>(args)...);
            }
        };
    };
    const auto page = make<SettingsView>(
        m_services.settings, m_services.themes, m_sidebar, m_services.scrolling, m_services.menuOptions,
        m_services.updates, m_services.errors,
        SettingsView::WindowActions{.closePage = withWindow([](MainWindow& self) { self.CloseSettings(); }),
                                    .openFolder = withWindow([](MainWindow& self, std::wstring path) {
                                        self.m_tabs->Active()->folder->GoTo(path);
                                    }),
                                    .closeProgram = withWindow([](MainWindow& self) { self.Close(); })});
    SettingsHost().Child(page);
    SettingsHost().Visibility(Microsoft::UI::Xaml::Visibility::Visible);
    SettingsHost().UpdateLayout();
    page.Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
}

void MainWindow::CloseSettings()
{
    m_placeBeforeSettings.reset();
    SettingsHost().Visibility(Microsoft::UI::Xaml::Visibility::Collapsed);
    SettingsHost().Child(nullptr);
    ViewButton().IsEnabled(true);
    ActiveView()->IsActive(true);
    ShowTabs();
}

bool MainWindow::HasLeftSettings() const
{
    const auto& folder = m_shownTab->folder;
    return m_shownTab != m_tabs->Active() || m_placeBeforeSettings->folder != folder->Folder().Text() ||
           m_placeBeforeSettings->search != folder->Search() ||
           // For example because of a wrong address.
           m_placeBeforeSettings->notice != folder->Notice() ||
           // The same folder was opened once more.
           (m_placeBeforeSettings->isLoaded && folder->State() == skerry::FolderState::Loading);
}

void MainWindow::ShowTabs()
{
    if (m_placeBeforeSettings && HasLeftSettings())
    {
        // Leads here again.
        CloseSettings();
        return;
    }
    TabStripHost().Visibility(m_tabs->HasSeveral() && !m_placeBeforeSettings
                                  ? Microsoft::UI::Xaml::Visibility::Visible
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
        const auto view = make_self<FolderView>(m_shownTab, m_services.viewOptions, m_services.menuOptions,
                                                m_services.scrolling, m_services.icons, m_services.errors);
        ContentHost().Children().Append(*view);
        m_views.emplace_back(m_shownTab, view);
    }
    ToolbarHost().Child(ActiveView()->Toolbar());
    ActiveView()->IsActive(true);
}

com_ptr<FolderView> MainWindow::ActiveView() const
{
    return std::ranges::find(m_views, m_shownTab, &decltype(m_views)::value_type::first)->second;
}

} // namespace winrt::Skerry::implementation
