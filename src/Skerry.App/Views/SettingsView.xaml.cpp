#include "pch.h"
#include "Views/SettingsView.xaml.h"
#if __has_include("SettingsView.g.cpp")
#include "SettingsView.g.cpp"
#endif

#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Language/Texts.h"
#include "Platform/ProgramLayout.h"
#include "ProgramVersion.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Settings/CommonCards.h"
#include "Slipway/Settings/Slipway.AppearanceView.xaml.h"
#include "Views/QuickAccessView.xaml.h"
#include "Views/FixedShortcuts.h"
#include "Views/MenuCard.h"
#include "Views/QuickActionsCard.h"
#include "Views/SidebarLayouts.h"
#include "Views/SidebarSections.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
namespace Icon = skerry::Icon;
using skerry::SizeKind;

namespace
{

constexpr const wchar_t* ErrorContext = L"Settings";

void OpenColorSettings(skerry::FileLauncher& launcher,
                       Microsoft::UI::Dispatching::DispatcherQueue const& dispatcher,
                       slipway::ErrorReporter& errors)
{
    launcher.Open(L"ms-settings:colors", [dispatcher, &errors](slipway::FileError error) {
        slipway::PostToUiThread(
            dispatcher, [&errors, error = std::move(error)] { errors.Report(L"Windows", error.Message()); });
    });
}

} // namespace

SettingsView::SettingsView(Services services, WindowActions window)
    : m_services{std::move(services)}, m_window{std::move(window)}
{
}

SettingsView::~SettingsView()
{
    m_services.options.Changed(m_optionsChanged);
    m_services.updates.Changed(m_updatesChanged);
    m_services.cloud->Changed(m_cloudChanged);
}

void SettingsView::InitializeComponent()
{
    SettingsViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    m_page = make_self<Slipway::implementation::TopicsPage>(slipway::CurrentTexts().settings(),
                                                            m_services.scrolling, m_services.icons,
                                                            m_services.errors, m_window.closePage);
    Content(*m_page);
    const auto update = [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_services.errors.Guard(ErrorContext, [&] { self->m_page->Update(); });
        }
    };
    m_optionsChanged = m_services.options.Changed(update);
    m_updatesChanged = m_services.updates.Changed(update);
    m_cloudChanged = m_services.cloud->Changed(update);

    const auto add = [this](const wchar_t* name, slipway::IconName icon, void (SettingsView::*show)()) {
        return m_page->AddTopic(name, icon, [weakSelf = get_weak(), show] {
            if (const auto self = weakSelf.get())
            {
                ((*self).*show)();
            }
        });
    };
    add(slipway::CurrentTexts().appearance(), Icon::Look, &SettingsView::ShowAppearance);
    add(texts.sidebar(), Icon::Sidebar, &SettingsView::ShowSidebar);
    add(texts.folderView(), Icon::Files, &SettingsView::ShowFolders);
    add(texts.hub(), Icon::Hub, &SettingsView::ShowHub);
    add(texts.contextMenu(), Icon::Keyboard, &SettingsView::ShowMenu);
    add(slipway::CurrentTexts().mouseAndKeyboard(), Icon::Mouse, &SettingsView::ShowInput);
    add(texts.startAndWindows(), Icon::Desktop, &SettingsView::ShowStart);
    m_languageTopic = add(slipway::CurrentTexts().language(), Icon::Language, &SettingsView::ShowLanguage);
    add(slipway::CurrentTexts().about(skerry::Identity.name).c_str(), Icon::Update, &SettingsView::ShowAbout);
    m_page->OpenLast(m_services.place);
}

void SettingsView::GoToLanguage()
{
    m_page->Open(m_languageTopic);
}

void SettingsView::AddSwitch(StackPanel const& card, const wchar_t* name, bool isOn,
                             std::function<void(bool)> change)
{
    card.Children().Append(slipway::CreateSwitchButton(name, isOn, m_services.errors, std::move(change)));
}

void SettingsView::AddSwitch(StackPanel const& card, const wchar_t* name, bool skerry::Settings::* setting)
{
    AddSwitch(card, name, m_services.settings.Current().*setting,
              [&settings = m_services.settings, setting](bool isOn) {
                  settings.Change([&](skerry::Settings& values) { values.*setting = isOn; });
              });
}

void SettingsView::AddSizes(StackPanel const& card, std::vector<SizeKind> kinds)
{
    for (const SizeKind kind : kinds)
    {
        const auto slider = skerry::CreateSizeSlider(m_services.options, kind, m_services.errors);
        card.Children().Append(slider.Element());
        m_page->KeepUpdated([slider] { slider.Update(); });
    }
}

void SettingsView::AddTextSize(StackPanel const& card)
{
    const auto slider =
        skerry::CreateSizeSlider(m_services.options, SizeKind::SidebarText, m_services.errors);
    const auto coupling = slipway::CreateSwitchButton(
        skerry::CurrentTexts().textFollowsIcons(), false, m_services.errors,
        [&options = m_services.options](bool isOn) { options.IsSidebarTextCoupled(isOn); });
    card.Children().Append(coupling);
    card.Children().Append(slider.Element());
    m_page->KeepUpdated([&options = m_services.options, slider, coupling] {
        const bool isCoupled = options.IsSidebarTextCoupled();
        coupling.IsChecked(isCoupled);
        slider.IsEnabled(!isCoupled);
        slider.Update();
    });
}

void SettingsView::AddPart(StackPanel const& card, skerry::WindowPart part)
{
    AddSwitch(card, (skerry::CurrentTexts().*skerry::WindowParts::Describe(part).text)(),
              m_services.parts.IsVisible(part),
              [&parts = m_services.parts, part](bool isOn) { parts.Show(part, isOn); });
}

void SettingsView::ShowAppearance()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    m_page->Page().Children().Append(make<Slipway::implementation::AppearanceView>(
        m_services.themes, m_services.background, m_services.chooser,
        [&launcher = m_services.launcher, &errors = m_services.errors, dispatcher = DispatcherQueue()] {
            OpenColorSettings(launcher, dispatcher, errors);
        },
        m_services.sections, m_services.icons, m_services.errors));
    const auto parts = slipway::AddCard(m_page->Page(), m_services.sections, texts.visibleInHeader(),
                                        L"settings.headerParts");
    for (const skerry::WindowParts::Description& part : skerry::WindowParts::All())
    {
        if (part.place == skerry::WindowParts::Place::Header)
        {
            AddPart(parts, part.part);
        }
    }
}

void SettingsView::ShowSidebar()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto folders =
        slipway::AddCard(m_page->Page(), sections, texts.quickAccess(), L"settings.quickAccess");
    folders.Children().Append(make<QuickAccessView>(m_services.sidebar, m_services.errors));

    const auto layouts = slipway::AddCard(m_page->Page(), sections, texts.view(), L"settings.sidebarLayouts");
    skerry::AddSidebarLayouts(layouts, m_services.sidebar, m_services.errors);

    const auto sizes = slipway::AddCard(m_page->Page(), sections, texts.sizes(), L"settings.sidebarSizes");
    slipway::AddHint(sizes, texts.sizesHint());
    AddSizes(sizes, {SizeKind::Sidebar});
    AddTextSize(sizes);
    const std::vector others{SizeKind::SidebarPadding, SizeKind::SidebarSpacing, SizeKind::SidebarWidth};
    AddSizes(sizes, others);
    slipway::AddButton(sizes, texts.resetSizes(), m_services.errors, [&options = m_services.options, others] {
        options.ResetSize(SizeKind::Sidebar);
        options.ResetSize(SizeKind::SidebarText);
        std::ranges::for_each(others, [&](SizeKind kind) { options.ResetSize(kind); });
    });

    const auto parts =
        slipway::AddCard(m_page->Page(), sections, texts.visibleInSidebar(), L"settings.sidebarParts");
    slipway::AddHint(parts, texts.sidebarOrderHint());
    skerry::AddSidebarSections(
        parts, m_services.parts, m_services.cloud, m_services.errors,
        [this](std::function<void()> update) { m_page->KeepUpdated(std::move(update)); });
    slipway::AddHint(parts, texts.cloudFoldersHint());
    AddPart(parts, skerry::WindowPart::NetworkDrives);
    slipway::AddHint(parts, texts.networkDrivesHint());
}

void SettingsView::ShowFolders()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto sizes = slipway::AddCard(m_page->Page(), sections, texts.sizes(), L"settings.folderSizes");
    slipway::AddHint(sizes, texts.sizesHint());
    const std::vector kinds{SizeKind::Tiles, SizeKind::Rows, SizeKind::RowSpacing};
    AddSizes(sizes, kinds);
    slipway::AddButton(sizes, texts.resetSizes(), m_services.errors, [&options = m_services.options, kinds] {
        std::ranges::for_each(kinds, [&](SizeKind kind) { options.ResetSize(kind); });
    });

    const auto behavior = slipway::AddCard(m_page->Page(), sections, texts.behavior(), L"settings.behavior");
    AddSwitch(behavior, texts.playPreviewAtOnce(), &skerry::Settings::playsPreviewAtOnce);
    AddSwitch(behavior, texts.rememberViews(), m_services.arrangements.AreRemembered(),
              [&arrangements = m_services.arrangements](bool isOn) { arrangements.AreRemembered(isOn); });
    AddSwitch(behavior, texts.showHiddenFiles(), m_services.arrangements.ShowsHiddenFiles(),
              [&arrangements = m_services.arrangements](bool isOn) { arrangements.ShowsHiddenFiles(isOn); });
    AddDragging(behavior);
}

void SettingsView::AddDragging(Microsoft::UI::Xaml::Controls::StackPanel const& card)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto add = [&](const wchar_t* name, auto skerry::Settings::* setting, const auto& choices) {
        std::vector<slipway::SettingChoice> drops;
        for (const auto& [drop, choice] : choices)
        {
            drops.push_back({choice, m_services.settings.Current().*setting == drop,
                             [&settings = m_services.settings, setting, drop] {
                                 settings.Change(
                                     [setting, drop](skerry::Settings& values) { values.*setting = drop; });
                             }});
        }
        slipway::AddChoices(card, name, std::move(drops), m_services.errors);
    };
    add(texts.insideDrop(), &skerry::Settings::insideDrop,
        std::array{std::pair{skerry::DropHabit::LikeExplorer, texts.likeExplorer()},
                   std::pair{skerry::DropHabit::Move, texts.move()},
                   std::pair{skerry::DropHabit::Copy, texts.copy()}});
    slipway::AddHint(card, texts.insideDropHint());
    add(texts.outsideDrop(), &skerry::Settings::outsideDrop,
        std::array{std::pair{skerry::OutsideDrop::Copy, texts.copy()},
                   std::pair{skerry::OutsideDrop::Move, texts.move()},
                   std::pair{skerry::OutsideDrop::Ask, texts.ask()}});
    slipway::AddHint(card, texts.outsideDropHint());
}

void SettingsView::ShowHub()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto view = slipway::AddCard(m_page->Page(), sections, texts.view(), L"settings.hubView");
    std::vector<slipway::SettingChoice> placements;
    for (const auto& [placement, name] : {std::pair{skerry::HubPlacement::InOrder, texts.placeInOrder()},
                                          std::pair{skerry::HubPlacement::Free, texts.placeFreely()}})
    {
        placements.push_back({name, m_services.hub->Placement() == placement,
                              [hub = m_services.hub, placement] { hub->Placement(placement); }});
    }
    slipway::AddChoices(view, texts.hubPlacement(), std::move(placements), m_services.errors);
    slipway::AddHint(view, texts.hubPlacementHint());
    AddSizes(view, {SizeKind::Hub});

    const auto websites = slipway::AddCard(m_page->Page(), sections, texts.websites(), L"settings.websites");
    AddSwitch(websites, texts.loadWebsiteIcons(), &skerry::Settings::loadsWebsiteIcons);
    AddSwitch(websites, texts.suggestWebsiteNames(), &skerry::Settings::suggestsWebsiteNames);
    slipway::AddHint(websites, texts.websitesHint());
}

void SettingsView::ShowInput()
{
    auto& sections = m_services.sections;
    slipway::AddScrollingCard(*m_page, sections, m_services.scrolling, m_services.errors);
    slipway::AddShortcutsCard(*m_page, sections, m_window.readCommands,
                              skerry::FixedShortcuts(m_services.commands), m_services.shortcuts,
                              m_services.icons, m_services.errors);
}

void SettingsView::ShowStart()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto start =
        slipway::AddCard(m_page->Page(), m_services.sections, skerry::Identity.name, L"settings.start");
    AddSwitch(start, texts.restoreTabs(), &skerry::Settings::restoresTabs);
    AddSwitch(start, texts.startWithHub(), &skerry::Settings::startsWithHub);
    slipway::AddStandbySwitch(start, skerry::Identity, m_services.settings, m_services.errors);
    ShowExplorerShortcut();
}

void SettingsView::ShowExplorerShortcut()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto card =
        slipway::AddCard(m_page->Page(), m_services.sections, L"Win+E", L"settings.explorerShortcut");
    const auto& shortcut = m_services.explorerShortcut;
    const auto button = slipway::CreateSwitchButton(
        texts.openWithWinE(), shortcut.IsOn(), m_services.errors,
        [weakSelf = get_weak(), &shortcut](bool isOn) {
            const auto error = isOn ? shortcut.TurnOn() : shortcut.TurnOff();
            const auto self = weakSelf.get();
            if (error && self)
            {
                self->m_page->Update();
                self->m_services.errors.Report(L"Win+E", error->kind == slipway::FileErrorKind::AlreadyExists
                                                             ? skerry::CurrentTexts().winETaken(error->path)
                                                             : error->Message());
            }
        });
    card.Children().Append(button);
    m_page->KeepUpdated([button, &shortcut] { button.IsChecked(shortcut.IsOn()); });
    slipway::AddHint(card, texts.winEHint());
}

void SettingsView::ShowMenu()
{
    skerry::AddQuickActionsCard(m_page->Page(), m_services.menu, m_services.sections, m_services.errors);
    skerry::AddMenuCard(m_page->Page(), {m_services.menu, m_services.sections, m_services.scrolling,
                                         m_services.icons, m_services.errors});
}

void SettingsView::ShowLanguage()
{
    slipway::AddLanguageCard(*m_page, m_services.sections, m_services.settings, m_services.icons,
                             m_services.errors, m_window.changeLanguage);
}

void SettingsView::ShowAbout()
{
    slipway::AddAboutCard(*m_page, m_services.sections,
                          {.program = skerry::Identity,
                           .version = L"" SKERRY_VERSION_TEXT,
                           .author = L"xcruell",
                           .logo = Icon::Skerry,
                           .credits = skerry::CurrentTexts().iconCredits(),
                           .openLicenses =
                               [open = m_window.openFolder] {
                                   // Leaves this page, and with it this handler.
                                   const auto action = open;
                                   action((slipway::ProgramDirectory() / L"licenses").wstring());
                               }},
                          m_services.icons, m_services.errors);
    slipway::AddUpdateCard(*m_page, m_services.sections, m_services.updates, m_services.dialogs,
                           m_services.scrolling, m_services.errors, m_window.closeProgram);
}

} // namespace winrt::Skerry::implementation
