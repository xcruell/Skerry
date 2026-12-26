#include "pch.h"
#include "Views/SettingsView.xaml.h"
#if __has_include("SettingsView.g.cpp")
#include "SettingsView.g.cpp"
#endif

#include "Controls/DraggableRows.h"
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
#include "Views/SidebarSections.h"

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
    m_languageTopic = AddTopic(texts.language(), Icon::Language, &SettingsView::ShowLanguage);
    AddTopic(texts.about(), Icon::Update, &SettingsView::ShowAbout);
    Topics().Children().GetAt(0).as<Controls::RadioButton>().IsChecked(true);
    SizeChanged(m_services.errors.Handler(get_weak(), ErrorContext,
                                          [](SettingsView& self, auto&&, auto&&) { self.FitTopics(); }));
}

void SettingsView::GoToLanguage()
{
    m_languageTopic.IsChecked(true);
}

Controls::RadioButton SettingsView::AddTopic(const wchar_t* name, Icon icon, void (SettingsView::*show)())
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
    return topic;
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

void SettingsView::AddPart(StackPanel const& card, skerry::WindowPart part)
{
    AddSwitch(card, (skerry::CurrentTexts().*skerry::WindowParts::Describe(part).text)(),
              m_services.parts.IsVisible(part),
              [&parts = m_services.parts, part](bool isOn) { parts.Show(part, isOn); });
}

void SettingsView::ShowAppearance()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    Page().Children().Append(make<AppearanceView>(m_services.themes, m_services.background,
                                                  m_services.chooser, m_services.launcher,
                                                  m_services.sections, m_services.icons, m_services.errors));
    const auto parts =
        skerry::AddCard(Page(), m_services.sections, texts.visibleInHeader(), L"settings.headerParts");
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
    skerry::AddHint(parts, texts.sidebarOrderHint());
    skerry::AddSidebarSections(parts, m_services.parts, m_services.cloud, m_services.errors,
                               [this](std::function<void()> update) { KeepUpdated(std::move(update)); });
    skerry::AddHint(parts, texts.cloudFoldersHint());
    AddPart(parts, skerry::WindowPart::NetworkDrives);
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
    AddSwitch(behavior, texts.playPreviewAtOnce(), &skerry::Settings::playsPreviewAtOnce);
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
    AddSwitch(card, texts.foreignEntries(), m_services.menu.ShowsForeignEntries(),
              [&menu = m_services.menu](bool isOn) { menu.ShowForeignEntries(isOn); });
    skerry::AddHint(card, texts.foreignEntriesHint());
    skerry::AddHint(card, texts.contextMenuHint());
    const Controls::StackPanel list;
    ListMenuEntries(list);
    card.Children().Append(list);
    skerry::AddButton(card, texts.resetOrder(), m_services.errors,
                      [weakSelf = get_weak(), weakList = make_weak(list)] {
                          const auto self = weakSelf.get();
                          if (const auto entries = weakList.get(); self && entries)
                          {
                              self->m_services.menu.Arrange({});
                              entries.Children().Clear();
                              self->ListMenuEntries(entries);
                          }
                      });
}

void SettingsView::ListMenuEntries(Controls::StackPanel const& list)
{
    std::vector<std::wstring> ids;
    std::vector<Controls::StackPanel> rows;
    for (const skerry::MenuOptions::Listed& entry : m_services.menu.All())
    {
        rows.push_back(skerry::CreateDraggableRow(skerry::CreateSwitchButton(
            hstring{entry.name}, m_services.menu.IsVisible(entry.id), m_services.errors,
            [&menu = m_services.menu, id = entry.id](bool isOn) { menu.Show(id, isOn); })));
        ids.push_back(entry.id);
    }
    skerry::AddDraggableRows(list, rows, m_services.errors,
                             [&menu = m_services.menu, ids](const std::vector<size_t>& places) {
                                 std::vector<std::wstring> order;
                                 std::ranges::transform(places, std::back_inserter(order),
                                                        [&](size_t place) { return ids[place]; });
                                 menu.Arrange(std::move(order));
                             });
}

void SettingsView::ShowLanguage()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto card = skerry::AddCard(Page(), m_services.sections, texts.language(), L"settings.language");
    std::vector<skerry::SettingChoice> choices;
    const auto add = [&](const wchar_t* name, const wchar_t* tag) {
        choices.push_back({name, m_services.settings.Current().language == tag,
                           [&settings = m_services.settings, change = m_window.changeLanguage, tag] {
                               settings.Change([tag](skerry::Settings& values) { values.language = tag; });
                               change();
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
