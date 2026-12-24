#include "pch.h"
#include "Views/SettingsView.xaml.h"
#if __has_include("SettingsView.g.cpp")
#include "SettingsView.g.cpp"
#endif

#include "Controls/ChoiceButton.h"
#include "Controls/SwitchButton.h"
#include "Language/Language.h"
#include "Platform/KnownFolders.h"
#include "ProgramVersion.h"
#include "Themes/ThemeResource.h"
#include "Views/AppearanceView.xaml.h"
#include "Views/QuickAccessView.xaml.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Settings";
constexpr double Percent = 100;

} // namespace

SettingsView::SettingsView(skerry::UserSettings& settings, skerry::ThemeService& themes,
                           com_ptr<skerry::SidebarViewModel> sidebar, skerry::WheelScrolling& scrolling,
                           skerry::MenuOptions& menu, skerry::UpdateViewModel& updates,
                           skerry::ErrorReporter& errors, WindowActions window)
    : m_settings{settings}, m_themes{themes}, m_sidebar{std::move(sidebar)}, m_scrolling{scrolling},
      m_menu{menu}, m_updates{updates}, m_errors{errors}, m_window{std::move(window)}
{
}

SettingsView::~SettingsView()
{
    m_updates.Changed(m_updatesChanged);
}

void SettingsView::InitializeComponent()
{
    SettingsViewT::InitializeComponent();
    ShowTexts();
    ShowLanguages();
    AppearanceHost().Child(make<AppearanceView>(m_themes, m_errors));
    QuickAccessHost().Child(make<QuickAccessView>(m_sidebar, m_errors));
    m_scrolling.Enable(PageScroller());
    ConnectScrollSpeed();
    ConnectUpdates();
    for (const skerry::MenuOptions::Description& entry : skerry::MenuOptions::All())
    {
        MenuSwitches().Children().Append(skerry::CreateSwitchButton(
            entry.Name(), m_menu.IsVisible(entry.entry), m_errors,
            [&menu = m_menu, id = entry.entry](bool isOn) { menu.Show(id, isOn); }));
    }

    CloseButton().Click([close = m_window.closePage, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, close);
    });
    KeyDown([close = m_window.closePage, &errors = m_errors](auto&&, Input::KeyRoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            if (args.Key() == Windows::System::VirtualKey::Escape)
            {
                args.Handled(true);
                close();
            }
        });
    });
    LicensesButton().Click([open = m_window.openFolder, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] { open((skerry::ProgramDirectory() / L"licenses").wstring()); });
    });
}

void SettingsView::ShowTexts()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    PageHeading().Text(texts.settings());
    Automation::AutomationProperties::SetName(CloseButton(), texts.closeSettings());
    Controls::ToolTipService::SetToolTip(CloseButton(), box_value(std::format(L"{} (Esc)", texts.close())));
    LanguageHeading().Text(texts.language());
    LanguageHint().Text(texts.languageHint());
    ScrollHeading().Text(texts.scrolling());
    Automation::AutomationProperties::SetName(ScrollSpeedSlider(), texts.scrollSpeed());
    MenuHeading().Text(texts.contextMenu());
    MenuHint().Text(texts.contextMenuHint());
    UpdateHeading().Text(texts.updates());
    AboutHeading().Text(texts.about());
    AuthorText().Text(texts.madeBy(L"xcruell"));
    VersionText().Text(texts.license(L"" SKERRY_VERSION_TEXT));
    IconCredits().Text(texts.iconCredits());
    LicensesButton().Content(box_value(hstring{texts.openLicenses()}));
}

void SettingsView::ShowLanguages()
{
    const auto add = [this](const wchar_t* name, const wchar_t* tag) {
        const auto choice = skerry::CreateChoiceButton(
            name, box_value(hstring{name}), m_settings.Current().language == tag, m_errors,
            [&settings = m_settings, tag] {
                settings.Change([tag](skerry::Settings& values) { values.language = tag; });
            });
        choice.Width(skerry::ThemeResource<double>(L"WideChoiceWidth"));
        LanguageChoices().Children().Append(choice);
    };
    add(skerry::CurrentTexts().languageLikeWindows(), L"");
    for (const skerry::Language& language : skerry::AllLanguages())
    {
        add(language.name, language.tag);
    }
}

void SettingsView::ConnectScrollSpeed()
{
    ScrollSpeedSlider().Maximum(skerry::WheelScrolling::MaximumSpeed * Percent);
    ScrollSpeedSlider().Minimum(skerry::WheelScrolling::MinimumSpeed * Percent);
    ScrollSpeedSlider().Value(m_scrolling.Speed() * Percent);
    ShowScrollSpeed();
    ScrollSpeedSlider().ValueChanged([weakSelf = get_weak()](auto&&, auto const& args) {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(ErrorContext, [&] {
                self->m_scrolling.Speed(args.NewValue() / Percent);
                self->ShowScrollSpeed();
            });
        }
    });
}

void SettingsView::ShowScrollSpeed()
{
    ScrollSpeedText().Text(skerry::CurrentTexts().wheelSpeed(std::lround(m_scrolling.Speed() * Percent)));
}

void SettingsView::ConnectUpdates()
{
    m_updatesChanged = m_updates.Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->ShowUpdates();
        }
    });
    UpdateButton().Click(
        [&updates = m_updates, &errors = m_errors, closeProgram = m_window.closeProgram](auto&&, auto&&) {
            errors.Guard(ErrorContext, [&] { updates.GoOn(closeProgram); });
        });
    ShowUpdates();
}

void SettingsView::ShowUpdates()
{
    UpdateText().Text(m_updates.Status());
    UpdateButton().Content(box_value(m_updates.NextStepName()));
    UpdateButton().IsEnabled(m_updates.CanGoOn());
}

} // namespace winrt::Skerry::implementation
