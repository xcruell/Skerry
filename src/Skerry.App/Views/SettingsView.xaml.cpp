#include "pch.h"
#include "Views/SettingsView.xaml.h"
#if __has_include("SettingsView.g.cpp")
#include "SettingsView.g.cpp"
#endif

#include "Controls/SwitchButton.h"
#include "Platform/KnownFolders.h"
#include "ProgramVersion.h"
#include "Views/AppearanceView.xaml.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Einstellungen";
constexpr double Percent = 100;

} // namespace

SettingsView::SettingsView(skerry::ThemeService& themes, skerry::WheelScrolling& scrolling,
                           skerry::MenuOptions& menu, skerry::ErrorReporter& errors,
                           std::function<void()> close, std::function<void(std::wstring folder)> openFolder)
    : m_themes{themes}, m_scrolling{scrolling}, m_menu{menu}, m_errors{errors}, m_close{std::move(close)},
      m_openFolder{std::move(openFolder)}
{
}

void SettingsView::InitializeComponent()
{
    SettingsViewT::InitializeComponent();
    AppearanceHost().Child(make<AppearanceView>(m_themes, m_errors));
    m_scrolling.Enable(PageScroller());
    ConnectScrollSpeed();
    for (const skerry::MenuOptions::Description& entry : skerry::MenuOptions::All())
    {
        MenuSwitches().Children().Append(skerry::CreateSwitchButton(
            entry.name, m_menu.IsVisible(entry.entry), m_errors,
            [&menu = m_menu, id = entry.entry](bool isOn) { menu.Show(id, isOn); }));
    }
    VersionText().Text(L"Skerry " SKERRY_VERSION_TEXT L", veröffentlicht unter der MIT-Lizenz.");

    CloseButton().Click(
        [close = m_close, &errors = m_errors](auto&&, auto&&) { errors.Guard(ErrorContext, close); });
    KeyDown([close = m_close, &errors = m_errors](auto&&, Input::KeyRoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            if (args.Key() == Windows::System::VirtualKey::Escape)
            {
                args.Handled(true);
                close();
            }
        });
    });
    LicensesButton().Click([open = m_openFolder, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] { open((skerry::ProgramDirectory() / L"licenses").wstring()); });
    });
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
    ScrollSpeedText().Text(
        std::format(L"Geschwindigkeit des Mausrads: {:.0f} %", m_scrolling.Speed() * Percent));
}

} // namespace winrt::Skerry::implementation
