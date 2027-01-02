#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Controls/FileDrag.h"
#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway.Core/Platform/ProgramStart.h"
#include "Slipway.Core/Platform/StandbyProcess.h"
#include "Slipway.Core/Platform/KnownFolders.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/CommandButton.h"
#include "Slipway/Controls/CommandSearch.h"
#include "Slipway/Controls/DraggableBorder.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Settings/Welcome.h"
#include "Slipway/Settings/WhatsNew.h"
#include "ProgramVersion.h"
#include "Platform/ProgramLayout.h"
#include "ViewModels/CommandLists.h"
#include "Views/BulkRenameView.xaml.h"
#include "Views/FolderLookDialog.h"
#include "Views/PropertiesDialog.h"
#include "Views/FolderView.xaml.h"
#include "Views/HubView.xaml.h"
#include "Views/NetworkDriveDialog.h"
#include "Views/SearchView.xaml.h"
#include "Views/PlacesView.xaml.h"
#include "Views/SettingsView.xaml.h"
#include "Views/SidebarView.xaml.h"
#include "Views/ComparisonPage.h"
#include "Views/DuplicatesPage.h"
#include "Views/RecycleBinPage.h"
#include "Views/StorageView.xaml.h"
#include "Views/TabStripView.xaml.h"
#include "Views/ViewOptionsView.xaml.h"

namespace winrt::Skerry::implementation
{

MainWindow::MainWindow(skerry::AppServices& services, std::function<void()> changeLanguage,
                       std::optional<skerry::StartFolder> onlyFolder, std::optional<Takeover> takeover)
    : m_services{services}, m_isForOneFolder{onlyFolder.has_value()},
      m_changeLanguage{std::move(changeLanguage)}, m_takeover{std::move(takeover)},
      m_sidebar{make_self<skerry::SidebarViewModel>(services.quickAccess, services.icons, services.looks,
                                                    services.settings, services.errors)},
      m_cloud{make_self<skerry::CloudFoldersViewModel>(services.directoryReader, services.thumbnails,
                                                       services.icons, services.looks, services.settings,
                                                       services.errors)},
      m_hub{make_self<skerry::HubViewModel>(services.settings, services.websites, services.shellThread,
                                            services.errors)},
      m_measurement{services.errors},
      m_tabs{make_self<skerry::FolderTabs>(
          TabCreator(services, m_sidebar, m_hub, m_pageRequests),
          slipway::FolderPath::Parse(slipway::UserDirectory().wstring()).Value(),
          m_takeover                                 ? m_takeover->tabs
          : onlyFolder                               ? skerry::OpenTabs{.folders = {onlyFolder->folder}}
          : services.settings.Current().restoresTabs ? services.settings.Current().openTabs
                                                     : skerry::OpenTabs{},
          services.errors)}
{
    if (!m_takeover && onlyFolder && !onlyFolder->selected.empty())
    {
        m_tabs->Active()->folder->SelectOnceRead(std::move(onlyFolder->selected));
    }
}

skerry::FolderTabs::CreateTab MainWindow::TabCreator(skerry::AppServices& services,
                                                     com_ptr<skerry::SidebarViewModel> sidebar,
                                                     com_ptr<skerry::HubViewModel> hub,
                                                     std::shared_ptr<const skerry::PageRequests> pages)
{
    return [&services, sidebar = std::move(sidebar), hub = std::move(hub),
            pages = std::move(pages)](skerry::FolderTabs& tabs, slipway::FolderPath start) {
        auto tab = std::make_shared<skerry::FolderTab>();
        tab->folder = make_self<skerry::FolderViewModel>(
            std::move(start), services.directoryReader, services.thumbnails, services.fileLauncher,
            services.arrangements, services.looks, services.icons, services.errors);
        tab->files = make_self<skerry::FileOperationsViewModel>(
            tab->folder, services.fileOperations, services.archives, services.clipboard, services.undo,
            [&services](const std::wstring& oldPath, const std::wstring& newPath) {
                services.looks.FollowRename(oldPath, newPath);
                services.arrangements.FollowRename(oldPath, newPath);
            },
            [&services](const std::wstring& text, std::function<void()> undo) {
                services.notices.Show(
                    text, slipway::Notices::Action{skerry::CurrentTexts().undo(), std::move(undo)});
            },
            skerry::FileOperationsViewModel::Watching{
                .begin =
                    [&services](std::wstring name, std::wstring folder) {
                        return services.operations.Begin(std::move(name), std::move(folder));
                    },
                .end =
                    [&services](const skerry::RunningOperations::Control& control) {
                        services.operations.End(control);
                    }},
            services.settings, services.errors);
        tab->commands = std::make_unique<skerry::CommandRegistry>(
            tab->folder, tab->files, services.viewOptions, tabs,
            skerry::TargetActions{tab->folder, sidebar, tabs, services.looks, hub, services.properties,
                                  services.fileLauncher, services.driveConnections, services.classicMenu,
                                  services.foreignMenu, pages},
            services.shortcuts);
        return tab;
    };
}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    m_frame = std::make_unique<slipway::WindowFrame>(*this, WindowSurface(), TitleBarView(),
                                                     m_services.platform, m_services.errors);
    const auto withActiveView = [weakWindow = get_weak()](void (FolderView::*action)()) {
        return [weakWindow, action] {
            if (const auto self = weakWindow.get())
            {
                ((*self->ActiveView()).*action)();
            }
        };
    };
    const auto search = make_self<SearchView>(m_tabs, m_services.settings, m_services.icons,
                                              m_services.errors, withActiveView(&FolderView::FocusItems),
                                              withActiveView(&FolderView::FocusFirstItem));
    SearchHost().Child(*search);
    HeaderContent().SizeChanged(m_services.errors.Handler(
        search->get_weak(), L"Search",
        [](SearchView& view, auto&&, Microsoft::UI::Xaml::SizeChangedEventArgs const& args) {
            view.AvailableWidth(args.NewSize().Width);
        }));
    TabStripHost().Child(make<TabStripView>(m_tabs, m_services.icons, m_services.looks, m_services.shortcuts,
                                            m_services.errors));
    SidebarHost().Child(make<SidebarView>(
        m_sidebar, m_cloud, m_tabs, m_services.contextMenu, m_services.scrolling, m_services.sections,
        m_services.viewOptions, m_services.parts, m_services.settings, m_services.icons, m_services.errors,
        m_pageRequests,
        SidebarView::Hub{
            .acceptsEntries =
                [weakWindow = get_weak()] {
                    const auto self = weakWindow.get();
                    return self && self->EditedHub();
                },
            .showArrival =
                [weakWindow = get_weak()](std::optional<Windows::Foundation::Point> position) {
                    const auto self = weakWindow.get();
                    if (const auto hub = self ? self->EditedHub() : nullptr)
                    {
                        hub->ShowArrival(position);
                    }
                },
            .accept =
                [weakWindow = get_weak()](skerry::HubItem item, Windows::Foundation::Point position) {
                    const auto self = weakWindow.get();
                    if (const auto hub = self ? self->EditedHub() : nullptr)
                    {
                        hub->Accept(std::move(item), position);
                    }
                }}));

    ConnectSidebarBorder();
    m_panes.emplace(std::vector{SurfaceHost(), ContentHost()}, m_services.settings, m_services.errors);

    m_glass = make_self<slipway::DesktopGlass>(AppWindow(), m_frame->Backdrop(), DesktopLayer(),
                                               m_services.wallpaper, m_services.errors);
    m_services.themes.Connect(WindowSurface(), {DesktopLayer(), ImageLayer(), SurfaceHost()}, m_glass);
    m_services.background->Connect(ImageLayer(), {.row = 2, .column = 1, .rows = 3, .columns = 2});
    // Reached only over parts that do not accept files.
    WindowSurface().DragOver(
        m_services.errors.Handler(get_weak(), L"Drag and drop",
                                  [](MainWindow&, auto&&, Microsoft::UI::Xaml::DragEventArgs const& args) {
                                      skerry::RefuseDrop(args);
                                  }));
    m_services.notices.Connect(WindowSurface());
    m_services.fileChooser.Connect(WindowSurface());
    TitleBarView().Logo(m_services.icons.Get(skerry::Icon::Skerry));
    ConnectParts();
    ConnectViewButton();
    ConnectBulkRenameButton();
    AddCommands();
    ConnectPageRequests();
    m_propertiesAsked = m_services.properties.Asked([weakWindow = get_weak()](const auto& paths) {
        if (const auto self = weakWindow.get())
        {
            skerry::ShowProperties(self->WindowSurface(), paths, self->m_services.properties,
                                   self->m_services.dialogs, self->m_services.errors);
        }
    });
    m_lookAsked = m_services.looks.Asked([weakWindow = get_weak()](const std::wstring& path) {
        if (const auto self = weakWindow.get())
        {
            skerry::AskForFolderLook(self->WindowSurface(), path, self->m_services.looks,
                                     self->m_services.icons, self->m_services.iconStore,
                                     self->m_services.fileChooser, self->m_services.dialogs,
                                     self->m_services.errors);
        }
    });

    // Drives and pinned folders may have changed while another program was in front.
    Activated([weakWindow = get_weak()](auto&&, Microsoft::UI::Xaml::WindowActivatedEventArgs const& args) {
        const auto self = weakWindow.get();
        if (self && args.WindowActivationState() != Microsoft::UI::Xaml::WindowActivationState::Deactivated)
        {
            self->m_services.errors.Guard(L"Sidebar", [&] {
                self->m_sidebar->Refresh();
                self->m_cloud->Refresh();
            });
            self->m_services.errors.Guard(L"Glass", [&] { self->m_glass->Refresh(); });
        }
    });

    m_services.operations.Connect(WindowSurface());
    m_frame->AskBeforeClosing([weakWindow = get_weak()] {
        const auto self = weakWindow.get();
        return !self || self->MayClose();
    });
    Closed([weakWindow = get_weak()](auto&&, auto&&) {
        if (const auto self = weakWindow.get())
        {
            self->Finish();
        }
    });

    m_tabsChanged = m_tabs->Changed([weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Main window", [&] { self->ShowTabs(); });
        }
    });
    ShowFirstContent();
}

bool MainWindow::MayClose()
{
    if (m_isReplaced || m_isClosingAnyway || !m_services.operations.IsBusy())
    {
        return true;
    }
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto dialog =
        slipway::BuildDialog(WindowSurface(), texts.stillTransferring(),
                             slipway::CreateText(texts.stillTransferringHint(), L"FormTextStyle"));
    // Has the focus, and Escape does the same.
    dialog.PrimaryButtonText(texts.keepRunning());
    dialog.SecondaryButtonText(texts.cancelAndClose());
    m_services.dialogs.Show(
        dialog, [weakWindow = get_weak()](Microsoft::UI::Xaml::Controls::ContentDialogResult chosen) {
            const auto self = weakWindow.get();
            if (self && chosen == Microsoft::UI::Xaml::Controls::ContentDialogResult::Secondary)
            {
                self->m_isClosingAnyway = true;
                self->m_services.operations.CancelAll();
                self->Close();
            }
        });
    return false;
}

void MainWindow::ShowFirstContent()
{
    slipway::TellAboutUpdate(WindowSurface(), skerry::Identity.name, L"" SKERRY_VERSION_TEXT,
                             {m_services.settings, m_services.dialogs, m_services.notices,
                              m_services.scrolling, m_services.errors});
    slipway::WelcomeAtFirstStart(
        WindowSurface(), skerry::Identity.name, skerry::Icon::Skerry,
        {m_services.settings, m_services.themes, m_services.icons, m_services.dialogs, m_services.errors},
        m_changeLanguage);
    if (auto takeover = std::exchange(m_takeover, std::nullopt))
    {
        // The user has just changed the language there, or at the very first start.
        if (m_services.settings.Current().shared.isFirstStart)
        {
            ShowPage(PageKind::Hub);
        }
        else
        {
            ShowPage(PageKind::Settings);
            get_self<SettingsView>(PageHost().Child().as<Skerry::SettingsView>())->GoToLanguage();
        }
        m_frame->TakePlace(takeover->place, std::move(takeover->arrived));
        return;
    }
    m_frame->Restore(m_services.settings.Current().shared.window);
    // Whoever starts Skerry for the first time gets to know the hub, which creates its tiles then.
    if (m_isForOneFolder)
    {
        ShowTabs();
        return;
    }
    if (m_services.settings.Current().startsWithHub || !m_services.settings.Current().hub)
    {
        ShowPage(PageKind::Hub);
        return;
    }
    ShowTabs();
}

void MainWindow::Prepare()
{
    m_isPrepared = true;
    m_sidebar->Refresh();
    m_cloud->Refresh();
    // Nobody looks, and a folder that is being watched cannot be ejected.
    for (const auto& [tab, view] : m_views)
    {
        tab->folder->Pause();
    }
    m_frame->Prepare();
}

void MainWindow::Appear()
{
    m_isPrepared = false;
    for (const auto& [tab, view] : m_views)
    {
        tab->folder->Resume();
    }
    m_frame->Appear();
}

MainWindow::Takeover MainWindow::HandOver(std::function<void()> arrived)
{
    m_isReplaced = true;
    m_hub->SaveEditing();
    m_frame->SkipAnimations(true);
    return {m_tabs->Remember(), m_frame->Place(), std::move(arrived)};
}

void MainWindow::Finish()
{
    m_services.errors.Guard(L"Glass", [&] { m_glass->Disconnect(); });
    // Nothing must change the content of a closed window any more, such as a folder that is still being read.
    m_tabs->Changed(m_tabsChanged);
    m_services.looks.Asked(m_lookAsked);
    m_services.properties.Asked(m_propertiesAsked);
    m_services.parts.Changed(m_partsChanged);
    m_services.viewOptions.Changed(m_viewOptionsChanged);
    m_commands.reset();
    for (const auto& [tab, view] : m_views)
    {
        view->Disconnect();
        tab->folder->Pause();
    }
    // Shows in the log whether an error belongs to closing.
    m_services.logger.Write(slipway::LogLevel::Info, L"Main window", L"Window closed");
    // Above all, a process that is no longer needed must not start the next one.
    if (m_isReplaced || m_isPrepared)
    {
        return;
    }
    // Work that the user has not finished must not get lost.
    m_hub->SaveEditing();
    m_services.dialogs.Clear();
    m_services.operations.Disconnect();
    m_services.errors.Guard(L"Notices", [&] { m_services.notices.Disconnect(); });
    if (!m_isForOneFolder)
    {
        m_services.errors.Guard(L"Window", [&] {
            m_services.settings.Change(
                [&](skerry::Settings& settings) { settings.shared.window = m_frame->Position(); });
        });
    }
    m_services.errors.Guard(L"Settings", [&] { m_services.settings.SaveNow(); });
    m_services.errors.Guard(L"Update", [&] {
        const bool isUpdating = m_services.updates.InstallAfterClosing();
        if (m_services.settings.Current().shared.staysReady && !isUpdating &&
            !slipway::IsWindowsShuttingDown())
        {
            // Takes a moment if another process is waiting.
            AppWindow().Hide();
            if (const auto error = slipway::StandbyProcess::Start(skerry::Identity))
            {
                m_services.errors.Report(L"Standby", error->Message());
            }
        }
    });
}

void MainWindow::ConnectParts()
{
    const auto guarded = [this](void (MainWindow::*action)()) {
        return [weakWindow = get_weak(), action] {
            if (const auto self = weakWindow.get())
            {
                self->m_services.errors.Guard(L"Main window", [&] { ((*self).*action)(); });
            }
        };
    };
    // The services live longer than the window.
    m_partsChanged = m_services.parts.Changed(guarded(&MainWindow::ShowParts));
    m_viewOptionsChanged = m_services.viewOptions.Changed(guarded(&MainWindow::ShowSidebarWidth));
    ShowParts();
}

void MainWindow::ShowParts()
{
    using Microsoft::UI::Xaml::Visibility;
    using skerry::WindowPart;
    const auto& parts = m_services.parts;
    const auto visibility = [&](WindowPart part) {
        return parts.IsVisible(part) ? Visibility::Visible : Visibility::Collapsed;
    };
    TitleBarView().IsTitleVisible(parts.IsVisible(WindowPart::LogoAndName));
    HubButton().Visibility(visibility(WindowPart::HubButton));
    BulkRenameButton().Visibility(visibility(WindowPart::BulkRenameButton));
    ViewButton().Visibility(visibility(WindowPart::ViewButton));
    ShowSidebarWidth();
}

void MainWindow::ShowSidebarWidth()
{
    using skerry::WindowPart;
    const auto& parts = m_services.parts;
    const bool isEmpty = !parts.IsVisible(WindowPart::QuickAccess) && !parts.IsVisible(WindowPart::ThisPc) &&
                         !parts.IsVisible(WindowPart::Drives) && !parts.IsVisible(WindowPart::CloudFolders);
    // Without its sections, the sidebar is only the edge beside the content.
    const double width = isEmpty
                             ? slipway::ThemeResource<Microsoft::UI::Xaml::Thickness>(L"ContentMargin").Right
                             : m_services.viewOptions.Size(skerry::SizeKind::SidebarWidth);
    SidebarHost().Width(width);
    m_sidebarBorder.Visibility(isEmpty ? Microsoft::UI::Xaml::Visibility::Collapsed
                                       : Microsoft::UI::Xaml::Visibility::Visible);
    TitleBarView().TitleWidth(std::max(0.0, width - slipway::ThemeResource<double>(L"NavigationWidth")));
}

void MainWindow::ConnectSidebarBorder()
{
    using Microsoft::UI::Xaml::Controls::Grid;
    auto& options = m_services.viewOptions;
    m_sidebarBorder = slipway::CreateDraggableBorder(
        skerry::CurrentTexts().sidebar(), m_services.errors,
        [&options](double distance) {
            options.Size(skerry::SizeKind::SidebarWidth,
                         options.Size(skerry::SizeKind::SidebarWidth) + distance);
        },
        [&options] { options.ResetSize(skerry::SizeKind::SidebarWidth); });
    m_sidebarBorder.HorizontalAlignment(Microsoft::UI::Xaml::HorizontalAlignment::Left);
    m_sidebarBorder.Width(slipway::ThemeResource<double>(L"SidebarBorderWidth"));
    m_sidebarBorder.Margin(slipway::ThemeResource<Microsoft::UI::Xaml::Thickness>(L"SidebarBorderMargin"));
    Grid::SetRow(m_sidebarBorder, 1);
    Grid::SetRowSpan(m_sidebarBorder, 2);
    Grid::SetColumn(m_sidebarBorder, 1);
    WindowSurface().Children().Append(m_sidebarBorder);
}

void MainWindow::ConnectViewButton()
{
    const wchar_t* const name = skerry::CurrentTexts().view();
    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(ViewButton(), name);
    Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(ViewButton(), box_value(hstring{name}));
    ViewIcon().Source(m_services.icons.Get(skerry::Icon::View));
    // Belongs to the tab that is active at this moment, and must not keep it alive any longer.
    ViewFlyout().Opening(m_services.errors.Handler(get_weak(), L"View", [](MainWindow& self, auto&&, auto&&) {
        self.ViewFlyout().Content(make<ViewOptionsView>(self.m_services.viewOptions,
                                                        self.m_services.arrangements, self.m_tabs->Active(),
                                                        self.m_services.errors));
    }));
    ViewFlyout().Closed(m_services.errors.Handler(
        get_weak(), L"View", [](MainWindow& self, auto&&, auto&&) { self.ViewFlyout().Content(nullptr); }));
}

void MainWindow::ConnectBulkRenameButton()
{
    // The page belongs to the active tab. Unlike in the menu, the button also closes it.
    slipway::Command command = m_tabs->Active()->commands->Find(skerry::CommandId::BulkRename);
    command.canExecute = [] { return true; };
    command.execute = [weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->TogglePage(PageKind::BulkRename);
        }
    };
    slipway::ConnectCommandButton(BulkRenameButton(), std::move(command), m_services.icons,
                                  m_services.errors)();
}

void MainWindow::AddCommands()
{
    using skerry::CommandId::Hub;
    using skerry::CommandId::Settings;
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    const slipway::Texts& texts = slipway::CurrentTexts();
    m_commands = std::make_unique<slipway::WindowCommands>(WindowSurface(), m_services.shortcuts,
                                                           m_services.icons, m_services.errors);
    const auto add = [this](slipway::CommandName id, const wchar_t* name, slipway::IconName icon,
                            slipway::Shortcut shortcut, void (*execute)(MainWindow&),
                            Microsoft::UI::Xaml::Controls::Button const& button) {
        m_commands->Add({.id = id,
                         .name = name,
                         .shortcut = std::move(shortcut),
                         .canExecute = [] { return true; },
                         .execute =
                             [weakWindow = get_weak(), execute] {
                                 if (const auto self = weakWindow.get())
                                 {
                                     execute(*self);
                                 }
                             },
                         .isChecked = [] { return false; },
                         .icon = icon},
                        button);
    };
    add(
        Hub, skerry::CurrentTexts().hub(), skerry::Icon::Hub, {VirtualKey::Home, VirtualKeyModifiers::Menu},
        [](MainWindow& self) { self.TogglePage(PageKind::Hub); }, HubButton());
    add(
        Settings, texts.settings(), skerry::Icon::Settings, {static_cast<VirtualKey>(VK_OEM_COMMA), Control},
        [](MainWindow& self) { self.TogglePage(PageKind::Settings); }, SettingsButton());
    add(
        skerry::CommandId::SearchCommands, texts.commandSearch(), skerry::Icon::Keyboard,
        {VirtualKey::P, Control | Shift}, [](MainWindow& self) { self.SearchCommands(); }, nullptr);
}

std::vector<slipway::Command> MainWindow::AllCommands() const
{
    std::vector<slipway::Command> commands = m_commands->All();
    std::ranges::copy(m_tabs->Active()->commands->All(), std::back_inserter(commands));
    return skerry::WithFullNames(std::move(commands));
}

void MainWindow::SearchCommands()
{
    if (!m_services.dialogs.IsShowing())
    {
        slipway::ShowCommandSearch(WindowSurface(),
                                   skerry::SearchableCommands(AllCommands(), m_page.has_value()),
                                   m_services.dialogs, m_services.icons, m_services.errors);
    }
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreateSettings()
{
    const auto withWindow = [weakWindow = get_weak()](auto action) {
        return [weakWindow, action](auto&&... args) {
            if (const auto self = weakWindow.get())
            {
                action(*self, std::forward<decltype(args)>(args)...);
            }
        };
    };
    return make<SettingsView>(
        SettingsView::Services{m_services.settings,
                               m_services.themes,
                               m_services.background,
                               m_services.fileChooser,
                               m_services.explorerShortcut,
                               m_services.fileLauncher,
                               m_sidebar,
                               m_cloud,
                               m_hub,
                               m_services.dialogs,
                               m_services.scrolling,
                               m_services.sections,
                               m_services.viewOptions,
                               m_services.parts,
                               m_services.arrangements,
                               m_services.menuOptions,
                               m_services.updates,
                               *m_tabs->Active()->commands,
                               m_services.shortcuts,
                               m_services.icons,
                               m_services.errors,
                               m_services.settingsPlace},
        SettingsView::WindowActions{.closePage = withWindow([](MainWindow& self) { self.ClosePage(); }),
                                    .openFolder = withWindow([](MainWindow& self, std::wstring path) {
                                        self.m_tabs->Active()->folder->GoTo(path);
                                    }),
                                    .closeProgram = withWindow([](MainWindow& self) { self.Close(); }),
                                    .changeLanguage = m_changeLanguage,
                                    .readCommands = [weakWindow = get_weak()] {
                                        const auto self = weakWindow.get();
                                        return self ? self->AllCommands() : std::vector<slipway::Command>{};
                                    }});
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreateHub()
{
    return make<HubView>(HubView::Services{{m_services.icons, m_services.looks, m_services.thumbnails,
                                            m_services.scrolling, m_services.errors},
                                           m_services.fileLauncher,
                                           m_services.fileChooser,
                                           m_services.dialogs,
                                           m_services.viewOptions},
                         m_hub, m_sidebar, m_tabs, PageClosing());
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreateBulkRename()
{
    return make<BulkRenameView>(m_tabs->Active(), m_services.settings, m_services.scrolling, m_services.icons,
                                m_services.dialogs, m_services.errors, PageClosing());
}

void MainWindow::ConnectPageRequests()
{
    const auto shows = [weakWindow = get_weak()](PageKind kind) {
        return [weakWindow, kind] {
            if (const auto self = weakWindow.get())
            {
                self->ShowPage(kind);
            }
        };
    };
    m_pageRequests->showThisPc = shows(PageKind::ThisPc);
    m_pageRequests->showQuickAccess = shows(PageKind::QuickAccess);
    m_pageRequests->showCloudFolders = [weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->ShowCloudFolders();
        }
    };
    m_pageRequests->showStorage = [weakWindow = get_weak()](const slipway::FolderPath& folder) {
        if (const auto self = weakWindow.get())
        {
            self->m_measurement.Show(folder);
            self->ShowPage(PageKind::Storage);
        }
    };
    m_pageRequests->showRecycleBin = shows(PageKind::RecycleBin);
    m_pageRequests->findDuplicates = [weakWindow = get_weak()](const slipway::FolderPath& folder) {
        if (const auto self = weakWindow.get())
        {
            self->m_pageFolders = {folder};
            self->ShowPage(PageKind::Duplicates);
        }
    };
    m_pageRequests->compareFolders = [weakWindow = get_weak()](const slipway::FolderPath& left,
                                                               const slipway::FolderPath& right) {
        if (const auto self = weakWindow.get())
        {
            self->m_pageFolders = {left, right};
            self->ShowPage(PageKind::Comparison);
        }
    };
    m_pageRequests->connectNetworkDrive = [weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->ConnectNetworkDrive();
        }
    };
}

void MainWindow::ConnectNetworkDrive()
{
    skerry::AskForNetworkDrive(WindowSurface(), m_services.icons, m_services.dialogs, m_services.errors,
                               [weakWindow = get_weak()](const skerry::NetworkDrive& drive) {
                                   const auto self = weakWindow.get();
                                   if (!self)
                                   {
                                       return;
                                   }
                                   const std::wstring root{drive.letter, L':', L'\\'};
                                   self->m_services.driveConnections.Connect(
                                       drive,
                                       [weakWindow, root, dispatcher = self->DispatcherQueue()] {
                                           slipway::PostToUiThread(dispatcher, [weakWindow, root] {
                                               if (const auto window = weakWindow.get())
                                               {
                                                   window->m_services.errors.Guard(
                                                       L"Drives", [&] { window->OpenNetworkDrive(root); });
                                               }
                                           });
                                       },
                                       self->m_tabs->Active()->folder->NoticeOnFailure(
                                           skerry::CurrentTexts().cannotConnect(drive.address)));
                               });
}

void MainWindow::OpenNetworkDrive(const std::wstring& root)
{
    // Whoever has just connected one wants to see it.
    m_services.settings.Change([](skerry::Settings& settings) { settings.showsNetworkDrives = true; });
    m_sidebar->Refresh();
    m_tabs->Active()->folder->GoTo(root);
}

void MainWindow::ShowCloudFolders()
{
    const std::vector<skerry::PinnedFolder> services = m_cloud->WantedFolders();
    if (services.size() != 1)
    {
        ShowPage(PageKind::CloudFolders);
        return;
    }
    m_tabs->Active()
        ->commands->ForTarget(skerry::CommandId::Open, {.paths = {services.front().path}, .isFolder = true})
        .Run();
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreatePlaces(PageKind kind)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    // The free space may have changed since the start.
    m_sidebar->Refresh();
    PlacesView::Content content =
        kind == PageKind::ThisPc ? PlacesView::Content{skerry::CurrentTexts().thisPc(),
                                                       m_sidebar->UserFolders(), m_sidebar->Drives()}
        : kind == PageKind::QuickAccess
            ? PlacesView::Content{texts.quickAccess(), m_sidebar->PinnedFolders()}
            : PlacesView::Content{.heading = m_cloud->Title(),
                                  .folders = m_sidebar->EntriesFor(m_cloud->WantedFolders()),
                                  .note = m_cloud->Note()};
    return make<PlacesView>(std::move(content), m_tabs, m_services.contextMenu, m_services.scrolling,
                            m_services.errors, PageClosing());
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreateStorage()
{
    return make<StorageView>(m_tabs->Active(), m_measurement, m_services.scrolling, m_services.icons,
                             m_services.errors, PageClosing());
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreateMarkedList(PageKind kind)
{
    const MarkedListView::Services services{m_services.scrolling, m_services.icons, m_services.errors};
    const auto& tab = m_tabs->Active();
    if (kind == PageKind::RecycleBin)
    {
        return skerry::CreateRecycleBinPage(tab, m_services.shellThread, services, PageClosing());
    }
    return kind == PageKind::Duplicates
               ? skerry::CreateDuplicatesPage(tab, m_pageFolders.front(), services, PageClosing())
               : skerry::CreateComparisonPage(tab, m_pageFolders.front(), m_pageFolders.back(), services,
                                              PageClosing());
}

std::function<void()> MainWindow::PageClosing()
{
    return [weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->ClosePage();
        }
    };
}

com_ptr<HubView> MainWindow::EditedHub()
{
    const auto page = PageHost().Child().try_as<Skerry::HubView>();
    const auto hub = page ? get_self<HubView>(page)->get_strong() : nullptr;
    return hub && hub->AcceptsEntries() ? hub : nullptr;
}

void MainWindow::TogglePage(PageKind kind)
{
    if (m_page && m_page->kind == kind)
    {
        ClosePage();
    }
    else
    {
        ShowPage(kind);
    }
}

void MainWindow::ShowPage(PageKind kind)
{
    const auto& tab = m_tabs->Active();
    m_page = OpenPage{kind,
                      tab,
                      tab->folder->Folder().Text(),
                      tab->folder->Search(),
                      tab->folder->Notice(),
                      tab->folder->State() != skerry::FolderState::Loading};
    ShowTabs();
    const auto page = CreatePage(kind);
    PageHost().Child(page);
    PageHost().Visibility(Microsoft::UI::Xaml::Visibility::Visible);
    PageHost().UpdateLayout();
    page.Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
}

Microsoft::UI::Xaml::Controls::Control MainWindow::CreatePage(PageKind kind)
{
    switch (kind)
    {
    case PageKind::Settings:
        return CreateSettings();
    case PageKind::Hub:
        return CreateHub();
    case PageKind::BulkRename:
        return CreateBulkRename();
    case PageKind::ThisPc:
    case PageKind::QuickAccess:
    case PageKind::CloudFolders:
        return CreatePlaces(kind);
    case PageKind::Storage:
        return CreateStorage();
    case PageKind::RecycleBin:
    case PageKind::Duplicates:
    case PageKind::Comparison:
        return CreateMarkedList(kind);
    }
    FAIL_FAST();
}

void MainWindow::ClosePage()
{
    m_page.reset();
    PageHost().Visibility(Microsoft::UI::Xaml::Visibility::Collapsed);
    PageHost().Child(nullptr);
    ShowTabs();
}

bool MainWindow::HasLeftPage() const
{
    const auto& tab = m_tabs->Active();
    return m_page->tab != tab || m_page->folder != tab->folder->Folder().Text() ||
           m_page->search != tab->folder->Search() ||
           // For example because of a wrong address.
           m_page->notice != tab->folder->Notice() ||
           // The same folder was opened once more.
           (m_page->isLoaded && tab->folder->State() == skerry::FolderState::Loading);
}

void MainWindow::ShowTabs()
{
    if (m_page && HasLeftPage())
    {
        // Leads here again.
        ClosePage();
        return;
    }
    if (m_page && m_tabs->Active()->folder->State() != skerry::FolderState::Loading)
    {
        // From now on, opening the same folder once more can be noticed.
        m_page->isLoaded = true;
    }
    TabStripHost().Visibility(m_tabs->HasSeveral() && !m_page ? Microsoft::UI::Xaml::Visibility::Visible
                                                              : Microsoft::UI::Xaml::Visibility::Collapsed);
    ViewButton().IsEnabled(!m_page);
    ShowPanes();
    RemoveClosedViews();
    RememberTabs();
    // Shown in the taskbar and by Alt+Tab.
    const slipway::FolderPath& folder = m_tabs->Active()->folder->Folder();
    Title(folder.Name());
    m_sidebar->ShowCurrentFolder(folder.Text());
    m_cloud->ShowCurrentFolder(folder.Text());
}

void MainWindow::ShowPanes()
{
    const skerry::FolderTabs::Tab active = m_tabs->Active();
    const skerry::FolderTabs::Tab beside = m_tabs->Beside();
    const bool isSplit = beside && !m_page;
    // The shortcuts of a folder must not work on files that nobody sees.
    const auto stateOf = [&](const skerry::FolderTabs::Tab& tab) {
        return m_page          ? skerry::PaneState::Hidden
               : tab == active ? skerry::PaneState::Active
               : tab == beside ? skerry::PaneState::Beside
                               : skerry::PaneState::Hidden;
    };
    const auto activeView = ViewOf(active);
    const auto show = [&](const com_ptr<FolderView>& view, bool isOnRight) {
        Microsoft::UI::Xaml::Controls::Grid::SetColumn(*view, isOnRight ? slipway::SplitPanes::Right
                                                                        : slipway::SplitPanes::Left);
    };
    show(activeView, m_tabs->IsActiveOnRight());
    if (beside)
    {
        show(ViewOf(beside), !m_tabs->IsActiveOnRight());
    }
    RightSurface().Visibility(isSplit ? Microsoft::UI::Xaml::Visibility::Visible
                                      : Microsoft::UI::Xaml::Visibility::Collapsed);
    m_panes->IsSplit(isSplit);
    if (const auto toolbar = activeView->Toolbar(); ToolbarHost().Child() != toolbar)
    {
        ToolbarHost().Child(toolbar);
    }
    // The active one comes last, because it takes the focus from the others.
    for (const auto& [tab, view] : m_views)
    {
        if (tab != active)
        {
            view->State(stateOf(tab), isSplit);
        }
    }
    activeView->State(stateOf(active), isSplit);
}

void MainWindow::RemoveClosedViews()
{
    std::erase_if(m_views, [&](const auto& entry) {
        const bool isClosed = std::ranges::find(m_tabs->All(), entry.first) == m_tabs->All().end();
        uint32_t index = 0;
        if (isClosed && ContentHost().Children().IndexOf(*entry.second, index))
        {
            ContentHost().Children().RemoveAt(index);
        }
        return isClosed;
    });
}

void MainWindow::RememberTabs()
{
    if (m_isForOneFolder)
    {
        return;
    }
    skerry::OpenTabs open = m_tabs->Remember();
    if (open != m_services.settings.Current().openTabs)
    {
        m_services.settings.Change([&](skerry::Settings& settings) { settings.openTabs = std::move(open); },
                                   slipway::SaveTime::Later);
    }
}

com_ptr<FolderView> MainWindow::ViewOf(const skerry::FolderTabs::Tab& tab)
{
    const auto known = std::ranges::find(m_views, tab, &decltype(m_views)::value_type::first);
    if (known != m_views.end())
    {
        return known->second;
    }
    const auto view = make_self<FolderView>(tab, m_services.viewOptions, m_services.contextMenu,
                                            m_services.scrolling, m_services.icons, m_services.settings,
                                            m_services.shortcuts, m_services.previews, m_services.dialogs,
                                            m_services.errors, [weakTabs = make_weak(m_tabs)] {
                                                if (const auto tabs = weakTabs.get())
                                                {
                                                    tabs->ActivateBeside();
                                                }
                                            });
    ContentHost().Children().Append(*view);
    tab->files->BulkRenameRequested([weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Bulk rename", [&] { self->ShowPage(PageKind::BulkRename); });
        }
    });
    m_views.emplace_back(tab, view);
    return view;
}

com_ptr<FolderView> MainWindow::ActiveView()
{
    return ViewOf(m_tabs->Active());
}

} // namespace winrt::Skerry::implementation
