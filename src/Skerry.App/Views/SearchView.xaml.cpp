#include "pch.h"
#include "Views/SearchView.xaml.h"
#if __has_include("SearchView.g.cpp")
#include "SearchView.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway/Controls/Motion.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Slipway/Commands/KeyNames.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml::Input;
using Windows::System::VirtualKey;

namespace
{

constexpr std::chrono::milliseconds OpeningTime{160};
// Even in narrow windows, the address keeps the rest.
constexpr double LargestShare = 0.3;
constexpr double LargestShareInUse = 0.6;

} // namespace

SearchView::SearchView(com_ptr<skerry::FolderTabs> tabs, skerry::UserSettings& settings,
                       skerry::IconProvider& icons, slipway::ErrorReporter& errors,
                       std::function<void()> leave, std::function<void()> showResult)
    : m_tabs{std::move(tabs)}, m_settings{settings}, m_icons{icons}, m_errors{errors},
      m_leave{std::move(leave)}, m_showResult{std::move(showResult)}
{
}

SearchView::~SearchView()
{
    m_tabs->Changed(m_tabsChanged);
}

void SearchView::InitializeComponent()
{
    SearchViewT::InitializeComponent();
    const wchar_t* const name = skerry::CurrentTexts().searchHere();
    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(SearchBox(), name);
    Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(SearchBox(), box_value(hstring{name}));
    SearchBox().PlaceholderText(
        std::format(L"{} ({})", skerry::CurrentTexts().search(),
                    slipway::DescribeKeys(Windows::System::VirtualKeyModifiers::Control, VirtualKey::F)));
    SearchBox().GotFocus(Guarded([](SearchView& self, auto&&, auto&&) {
        self.m_isInUse = true;
        self.UpdateWidth(true);
        self.UpdateButton();
    }));
    SearchBox().LostFocus(Guarded([](SearchView& self, auto&&, auto&&) {
        self.m_isInUse = false;
        self.UpdateWidth(true);
        self.UpdateButton();
    }));
    using namespace Microsoft::UI::Xaml::Media::Animation;
    Storyboard::SetTarget(m_widthAnimation, *this);
    Storyboard::SetTargetProperty(m_widthAnimation, L"Width");
    m_widthAnimation.Duration(Microsoft::UI::Xaml::DurationHelper::FromTimeSpan(OpeningTime));
    m_widthAnimation.EasingFunction(CubicEase{});
    m_widthAnimation.EnableDependentAnimation(true);
    // Afterwards the width set by UpdateWidth applies.
    m_widthAnimation.FillBehavior(FillBehavior::Stop);
    m_resizing.Children().Append(m_widthAnimation);

    SubfoldersIcon().Source(m_icons.Get(skerry::Icon::Folder));
    ConnectButton(SubfoldersButton(), skerry::CurrentTexts().searchSubfolders(),
                  &skerry::Settings::searchesSubfolders);
    ContentsIcon().Source(m_icons.Get(skerry::Icon::FileContents));
    ConnectButton(ContentsButton(), skerry::CurrentTexts().searchContents(),
                  &skerry::Settings::searchesContents);
    SearchBox().TextChanged(Guarded([](SearchView& self, auto&&, auto&&) {
        self.UpdateButton();
        self.Search();
    }));
    SearchBox().KeyDown(Guarded([](SearchView& self, auto&&, KeyRoutedEventArgs const& args) {
        if (args.Key() == VirtualKey::Escape)
        {
            args.Handled(true);
            self.SearchBox().Text({});
            self.m_leave();
        }
        else if (args.Key() == VirtualKey::Enter || args.Key() == VirtualKey::Down)
        {
            args.Handled(true);
            self.m_showResult();
        }
    }));

    KeyboardAccelerator accelerator;
    accelerator.Key(VirtualKey::F);
    accelerator.Modifiers(Windows::System::VirtualKeyModifiers::Control);
    accelerator.Invoked(
        Guarded([](SearchView& self, auto&&, KeyboardAcceleratorInvokedEventArgs const& args) {
            args.Handled(true);
            self.SearchBox().Focus(Microsoft::UI::Xaml::FocusState::Keyboard);
            self.SearchBox().SelectAll();
        }));
    KeyboardAccelerators().Append(accelerator);

    // Every tab has its own search, and navigating clears it. While the user types, both are the same.
    m_tabsChanged = m_tabs->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Search", [&] {
                const std::wstring& search = self->m_tabs->Active()->folder->Search();
                if (self->SearchBox().Text() != search)
                {
                    self->SearchBox().Text(search);
                }
            });
        }
    });
}

void SearchView::ConnectButton(Microsoft::UI::Xaml::Controls::Primitives::ToggleButton const& button,
                               const wchar_t* name, bool skerry::Settings::* setting)
{
    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(button, name);
    Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(button, box_value(hstring{name}));
    button.IsChecked(m_settings.Current().*setting);
    button.Click(
        Guarded([setting](SearchView& self, Windows::Foundation::IInspectable const& sender, auto&&) {
            const bool isWanted =
                sender.as<Microsoft::UI::Xaml::Controls::Primitives::ToggleButton>().IsChecked().Value();
            self.m_settings.Change([&](skerry::Settings& settings) { settings.*setting = isWanted; });
            self.Search();
        }));
}

void SearchView::Search()
{
    const skerry::Settings& settings = m_settings.Current();
    m_tabs->Active()->folder->Search(
        std::wstring{SearchBox().Text()},
        {.includesSubfolders = settings.searchesSubfolders, .includesContents = settings.searchesContents});
}

void SearchView::UpdateButton()
{
    using Microsoft::UI::Xaml::Visibility;
    const auto visibility =
        m_isInUse || !SearchBox().Text().empty() ? Visibility::Visible : Visibility::Collapsed;
    SubfoldersButton().Visibility(visibility);
    ContentsButton().Visibility(visibility);
}

void SearchView::AvailableWidth(double width)
{
    m_availableWidth = width;
    UpdateWidth(false);
}

void SearchView::UpdateWidth(bool isAnimated)
{
    const double width =
        std::min(slipway::ThemeResource<double>(m_isInUse ? L"SearchOpenWidth" : L"SearchWidth"),
                 m_availableWidth * (m_isInUse ? LargestShareInUse : LargestShare));
    const double previousWidth = ActualWidth();
    m_resizing.Stop();
    Width(width);
    if (isAnimated && slipway::AnimationsEnabled())
    {
        m_widthAnimation.From(previousWidth);
        m_widthAnimation.To(width);
        m_resizing.Begin();
    }
}

} // namespace winrt::Skerry::implementation
