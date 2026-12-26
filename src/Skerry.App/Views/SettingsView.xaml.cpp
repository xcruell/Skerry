#include "pch.h"
#include "Views/SettingsView.xaml.h"
#if __has_include("SettingsView.g.cpp")
#include "SettingsView.g.cpp"
#endif

#include "Controls/PageClosing.h"
#include "Controls/SettingsCard.h"
#include "Controls/StyledElements.h"
#include "Controls/SwitchButton.h"
#include "Language/Language.h"
#include "Platform/KnownFolders.h"
#include "ProgramVersion.h"
#include "Themes/ThemeResource.h"
#include "Views/AppearanceView.xaml.h"
#include "Views/QuickAccessView.xaml.h"
#include "Views/ShortcutOverview.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using skerry::Icon;
using skerry::SizeKind;
using skerry::ThemeResource;

namespace
{

constexpr const wchar_t* ErrorContext = L"Settings";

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
    PageHeading().Text(texts.settings());
    m_services.scrolling.Enable(PageScroller());
    m_services.scrolling.Enable(TopicScroller());
    skerry::EnablePageClosing(*this, CloseButton(), m_services.errors, m_window.closePage);
    const auto update = [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_services.errors.Guard(ErrorContext, [&] { self->Update(); });
        }
    };
    m_optionsChanged = m_services.options.Changed(update);
    m_updatesChanged = m_services.updates.Changed(update);
    m_cloudChanged = m_services.cloud->Changed(update);

    AddTopic(texts.appearance(), Icon::Look, &SettingsView::ShowAppearance);
    AddTopic(texts.sidebar(), Icon::Sidebar, &SettingsView::ShowSidebar);
    AddTopic(texts.folderView(), Icon::Files, &SettingsView::ShowFolders);
    AddTopic(texts.hub(), Icon::Hub, &SettingsView::ShowHub);
    AddTopic(texts.mouseAndKeyboard(), Icon::Mouse, &SettingsView::ShowInput);
    AddTopic(texts.contextMenu(), Icon::Keyboard, &SettingsView::ShowMenu);
    AddTopic(texts.language(), Icon::Language, &SettingsView::ShowLanguage);
    AddTopic(texts.about(), Icon::Update, &SettingsView::ShowAbout);
    Topics().Children().GetAt(0).as<Controls::RadioButton>().IsChecked(true);
    SizeChanged(m_services.errors.Handler(get_weak(), ErrorContext,
                                          [](SettingsView& self, auto&&, auto&&) { self.FitTopics(); }));
}

void SettingsView::AddTopic(const wchar_t* name, Icon icon, void (SettingsView::*show)())
{
    const auto text = skerry::CreateText(name, L"TopicNameStyle");
    StackPanel content;
    content.Orientation(Controls::Orientation::Horizontal);
    content.Spacing(ThemeResource<double>(L"MenuColumnSpacing"));
    content.Children().Append(skerry::CreateIcon(m_services.icons.Get(icon), L"RowIconSize"));
    content.Children().Append(text);
    Controls::RadioButton topic;
    topic.Style(ThemeResource<Microsoft::UI::Xaml::Style>(L"TopicStyle"));
    topic.Content(content);
    Automation::AutomationProperties::SetName(topic, name);
    Controls::ToolTipService::SetToolTip(topic, box_value(hstring{name}));
    topic.Checked(m_services.errors.Handler(
        get_weak(), ErrorContext, [show, topicName = hstring{name}](SettingsView& self, auto&&, auto&&) {
            self.m_updates.clear();
            self.Page().Children().Clear();
            (self.*show)();
            self.PageScroller().ScrollTo(
                0, 0, Controls::ScrollingScrollOptions{Controls::ScrollingAnimationMode::Disabled});
        }));
    Topics().Children().Append(topic);
    m_topicNames.push_back(text);
}

void SettingsView::FitTopics()
{
    const bool isWide = ActualWidth() >= ThemeResource<double>(L"SettingsTopicNamesMinWidth");
    for (const auto& name : m_topicNames)
    {
        name.Visibility(isWide ? Visibility::Visible : Visibility::Collapsed);
    }
}

void SettingsView::KeepUpdated(std::function<void()> update)
{
    update();
    m_updates.push_back(std::move(update));
}

void SettingsView::Update()
{
    for (const auto& update : m_updates)
    {
        update();
    }
}

void SettingsView::AddSwitch(StackPanel const& card, const wchar_t* name, bool isOn,
                             std::function<void(bool)> change)
{
    card.Children().Append(skerry::CreateSwitchButton(name, isOn, m_services.errors, std::move(change)));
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
        KeepUpdated([slider] { slider.Update(); });
    }
}

void SettingsView::AddTextSize(StackPanel const& card)
{
    const auto slider =
        skerry::CreateSizeSlider(m_services.options, SizeKind::SidebarText, m_services.errors);
    const auto coupling = skerry::CreateSwitchButton(
        skerry::CurrentTexts().textFollowsIcons(), false, m_services.errors,
        [&options = m_services.options](bool isOn) { options.IsSidebarTextCoupled(isOn); });
    card.Children().Append(coupling);
    card.Children().Append(slider.Element());
    KeepUpdated([&options = m_services.options, slider, coupling] {
        const bool isCoupled = options.IsSidebarTextCoupled();
        coupling.IsChecked(isCoupled);
        slider.IsEnabled(!isCoupled);
        slider.Update();
    });
}

void SettingsView::AddParts(StackPanel const& card, bool areInSidebar)
{
    for (const skerry::WindowParts::Description& part : skerry::WindowParts::All())
    {
        if (part.isInSidebar == areInSidebar)
        {
            AddSwitch(card, (skerry::CurrentTexts().*part.text)(), m_services.parts.IsVisible(part.part),
                      [&parts = m_services.parts, id = part.part](bool isOn) { parts.Show(id, isOn); });
        }
    }
}

void SettingsView::AddCloudServices(StackPanel const& card)
{
    StackPanel switches;
    switches.Margin(skerry::ThemeResource<Thickness>(L"SettingIndent"));
    card.Children().Append(switches);
    KeepUpdated([this, switches, shown = std::vector<skerry::PinnedFolder>{}]() mutable {
        const auto& cloud = m_services.cloud;
        // The section switch is enough for a single service. While it is off, none is found.
        auto services = cloud->Services();
        if (services.size() == 1 && cloud->IsWanted(services.front().path))
        {
            services.clear();
        }
        // New switches would take the focus away from the one that was just used.
        if (services == shown)
        {
            return;
        }
        shown = std::move(services);
        switches.Children().Clear();
        for (const skerry::PinnedFolder& service : shown)
        {
            AddSwitch(switches, service.name.c_str(), cloud->IsWanted(service.path),
                      [cloud, path = service.path](bool isOn) { cloud->Want(path, isOn); });
        }
    });
}

void SettingsView::ShowAppearance()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    Page().Children().Append(make<AppearanceView>(m_services.themes, m_services.background,
                                                  m_services.chooser, m_services.launcher,
                                                  m_services.sections, m_services.icons, m_services.errors));
    const auto parts =
        skerry::AddCard(Page(), m_services.sections, texts.visibleInHeader(), L"settings.headerParts");
    AddParts(parts, false);
}

void SettingsView::ShowSidebar()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto folders = skerry::AddCard(Page(), sections, texts.quickAccess(), L"settings.quickAccess");
    folders.Children().Append(make<QuickAccessView>(m_services.sidebar, m_services.errors));

    const auto sizes = skerry::AddCard(Page(), sections, texts.sizes(), L"settings.sidebarSizes");
    skerry::AddHint(sizes, texts.sizesHint());
    AddSizes(sizes, {SizeKind::Sidebar});
    AddTextSize(sizes);
    const std::vector others{SizeKind::SidebarPadding, SizeKind::SidebarSpacing, SizeKind::SidebarWidth};
    AddSizes(sizes, others);
    skerry::AddButton(sizes, texts.resetSizes(), m_services.errors, [&options = m_services.options, others] {
        options.ResetSize(SizeKind::Sidebar);
        options.ResetSize(SizeKind::SidebarText);
        std::ranges::for_each(others, [&](SizeKind kind) { options.ResetSize(kind); });
    });

    const auto parts = skerry::AddCard(Page(), sections, texts.visibleInSidebar(), L"settings.sidebarParts");
    AddParts(parts, true);
    AddCloudServices(parts);
    skerry::AddHint(parts, texts.cloudFoldersHint());
    skerry::AddHint(parts, texts.networkDrivesHint());
}

void SettingsView::ShowFolders()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto sizes = skerry::AddCard(Page(), sections, texts.sizes(), L"settings.folderSizes");
    skerry::AddHint(sizes, texts.sizesHint());
    const std::vector kinds{SizeKind::Tiles, SizeKind::Rows, SizeKind::RowSpacing};
    AddSizes(sizes, kinds);
    skerry::AddButton(sizes, texts.resetSizes(), m_services.errors, [&options = m_services.options, kinds] {
        std::ranges::for_each(kinds, [&](SizeKind kind) { options.ResetSize(kind); });
    });

    const auto behavior = skerry::AddCard(Page(), sections, texts.behavior(), L"settings.behavior");
    AddSwitch(behavior, texts.restoreTabs(), &skerry::Settings::restoresTabs);
    AddSwitch(behavior, texts.rememberViews(), m_services.arrangements.AreRemembered(),
              [&arrangements = m_services.arrangements](bool isOn) { arrangements.AreRemembered(isOn); });
    std::vector<skerry::SettingChoice> drops;
    for (const auto& [drop, name] : {std::pair{skerry::OutsideDrop::Copy, texts.copy()},
                                     std::pair{skerry::OutsideDrop::Move, texts.move()},
                                     std::pair{skerry::OutsideDrop::Ask, texts.ask()}})
    {
        drops.push_back({name, m_services.settings.Current().outsideDrop == drop,
                         [&settings = m_services.settings, drop] {
                             settings.Change([drop](skerry::Settings& values) { values.outsideDrop = drop; });
                         }});
    }
    skerry::AddChoices(behavior, texts.outsideDrop(), std::move(drops), m_services.errors);
    skerry::AddHint(behavior, texts.outsideDropHint());
}

void SettingsView::ShowHub()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto view = skerry::AddCard(Page(), sections, texts.view(), L"settings.hubView");
    AddSwitch(view, texts.startWithHub(), &skerry::Settings::startsWithHub);
    std::vector<skerry::SettingChoice> placements;
    for (const auto& [placement, name] : {std::pair{skerry::HubPlacement::InOrder, texts.placeInOrder()},
                                          std::pair{skerry::HubPlacement::Free, texts.placeFreely()}})
    {
        placements.push_back({name, m_services.hub->Placement() == placement,
                              [hub = m_services.hub, placement] { hub->Placement(placement); }});
    }
    skerry::AddChoices(view, texts.hubPlacement(), std::move(placements), m_services.errors);
    skerry::AddHint(view, texts.hubPlacementHint());
    AddSizes(view, {SizeKind::Hub});

    const auto websites = skerry::AddCard(Page(), sections, texts.websites(), L"settings.websites");
    AddSwitch(websites, texts.loadWebsiteIcons(), &skerry::Settings::loadsWebsiteIcons);
    AddSwitch(websites, texts.suggestWebsiteNames(), &skerry::Settings::suggestsWebsiteNames);
    skerry::AddHint(websites, texts.websitesHint());
}

void SettingsView::ShowInput()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto scrolling = skerry::AddCard(Page(), sections, texts.scrolling(), L"settings.scrolling");
    constexpr double Percent = 100;
    const skerry::ValueSlider speed{
        {.name = texts.scrollSpeed(),
         .unit = L"%",
         .factor = Percent,
         .minimum = skerry::WheelScrolling::MinimumSpeed,
         .maximum = skerry::WheelScrolling::MaximumSpeed,
         .step = ThemeResource<double>(L"ScrollSpeedSliderStep"),
         .read = [&wheel = m_services.scrolling] { return wheel.Speed(); },
         .write = [&wheel = m_services.scrolling](double value) { wheel.Speed(value); },
         .reset = [&wheel = m_services.scrolling] { wheel.Speed(1); }},
        m_services.errors};
    scrolling.Children().Append(speed.Element());

    const auto shortcuts = skerry::AddCard(Page(), sections, texts.shortcuts(), L"settings.keys");
    skerry::ShowShortcuts(shortcuts, m_services.commands);
    ShowExplorerShortcut();
}

void SettingsView::ShowExplorerShortcut()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto card = skerry::AddCard(Page(), m_services.sections, L"Win+E", L"settings.explorerShortcut");
    const auto& shortcut = m_services.explorerShortcut;
    const auto button = skerry::CreateSwitchButton(
        texts.openWithWinE(), shortcut.IsOn(), m_services.errors,
        [weakSelf = get_weak(), &shortcut](bool isOn) {
            const auto error = isOn ? shortcut.TurnOn() : shortcut.TurnOff();
            const auto self = weakSelf.get();
            if (error && self)
            {
                self->Update();
                self->m_services.errors.Report(L"Win+E", error->kind == skerry::FileErrorKind::AlreadyExists
                                                             ? skerry::CurrentTexts().winETaken(error->path)
                                                             : error->Message());
            }
        });
    card.Children().Append(button);
    KeepUpdated([button, &shortcut] { button.IsChecked(shortcut.IsOn()); });
    skerry::AddHint(card, texts.winEHint());
}

void SettingsView::ShowMenu()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto card =
        skerry::AddCard(Page(), m_services.sections, texts.contextMenu(), L"settings.contextMenu");
    skerry::AddHint(card, texts.contextMenuHint());
    for (const skerry::MenuOptions::Description& entry : skerry::MenuOptions::All())
    {
        AddSwitch(card, entry.Name(), m_services.menu.IsVisible(entry.entry),
                  [&menu = m_services.menu, id = entry.entry](bool isOn) { menu.Show(id, isOn); });
    }
}

void SettingsView::ShowLanguage()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto card = skerry::AddCard(Page(), m_services.sections, texts.language(), L"settings.language");
    std::vector<skerry::SettingChoice> choices;
    const auto add = [&](const wchar_t* name, const wchar_t* tag) {
        choices.push_back(
            {name, m_services.settings.Current().language == tag, [&settings = m_services.settings, tag] {
                 settings.Change([tag](skerry::Settings& values) { values.language = tag; });
             }});
    };
    add(texts.languageLikeWindows(), L"");
    for (const skerry::Language& language : skerry::AllLanguages())
    {
        add(language.name, language.tag);
    }
    skerry::AddChoices(card, texts.languageHint(), std::move(choices), m_services.errors);
}

void SettingsView::ShowAbout()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& sections = m_services.sections;
    const auto about = skerry::AddCard(Page(), sections, texts.about(), L"settings.about");
    const auto logo = skerry::CreateIcon(m_services.icons.Get(Icon::Skerry), L"LogoSize");
    logo.HorizontalAlignment(HorizontalAlignment::Left);
    logo.Margin(ThemeResource<Thickness>(L"SettingRowMargin"));
    about.Children().Append(logo);
    Controls::HyperlinkButton repository;
    repository.Style(ThemeResource<Microsoft::UI::Xaml::Style>(L"LinkStyle"));
    repository.Content(box_value(L"github.com/xcruell/Skerry"));
    repository.NavigateUri(Windows::Foundation::Uri{L"https://github.com/xcruell/Skerry"});
    StackPanel author;
    author.Orientation(Controls::Orientation::Horizontal);
    author.Children().Append(skerry::CreateText(texts.madeBy(L"xcruell"), L"AuthorStyle"));
    author.Children().Append(repository);
    about.Children().Append(author);
    skerry::AddHint(about, texts.license(L"" SKERRY_VERSION_TEXT));
    skerry::AddHint(about, texts.iconCredits());
    skerry::AddButton(about, texts.openLicenses(), m_services.errors, [open = m_window.openFolder] {
        // Leaves this page, and with it this handler.
        const auto action = open;
        action((skerry::ProgramDirectory() / L"licenses").wstring());
    });

    const auto updates = skerry::AddCard(Page(), sections, texts.updates(), L"settings.updates");
    const auto status = skerry::AddHint(updates, {});
    Automation::AutomationProperties::SetLiveSetting(status,
                                                     Automation::Peers::AutomationLiveSetting::Polite);
    const auto next = skerry::AddButton(
        updates, L"", m_services.errors,
        [&model = m_services.updates, close = m_window.closeProgram] { model.GoOn(close); });
    KeepUpdated([&model = m_services.updates, status, next] {
        status.Text(model.Status());
        next.Content(box_value(model.NextStepName()));
        next.IsEnabled(model.CanGoOn());
    });
}

} // namespace winrt::Skerry::implementation
