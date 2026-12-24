#include "pch.h"
#include "Views/AppearanceView.xaml.h"
#if __has_include("AppearanceView.g.cpp")
#include "AppearanceView.g.cpp"
#endif

#include "Controls/ChoiceButton.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

namespace
{

// A circle with the two colors of the style, and its name below.
UIElement CreateSwatch(const skerry::ColorStyle& style, hstring const& styleName)
{
    const auto addStop = [](GradientBrush const& brush, skerry::ColorValue color, double offset) {
        GradientStop stop;
        stop.Color({255, color.red, color.green, color.blue});
        stop.Offset(offset);
        brush.GradientStops().Append(stop);
    };
    LinearGradientBrush fill;
    fill.StartPoint({0, 0});
    fill.EndPoint({1, 1});
    addStop(fill, style.dark.accent, 0.35);
    addStop(fill, style.dark.cornerGlow, 1);

    const double size = skerry::ThemeResource<double>(L"SwatchSize");
    Shapes::Ellipse circle;
    circle.Width(size);
    circle.Height(size);
    circle.Fill(fill);

    TextBlock name;
    name.Text(styleName);
    name.HorizontalAlignment(HorizontalAlignment::Center);

    StackPanel swatch;
    swatch.Spacing(skerry::ThemeResource<double>(L"SwatchSpacing"));
    swatch.Children().Append(circle);
    swatch.Children().Append(name);
    return swatch;
}

} // namespace

AppearanceView::AppearanceView(skerry::ThemeService& themes, skerry::ErrorReporter& errors)
    : m_themes{themes}, m_errors{errors}
{
}

void AppearanceView::InitializeComponent()
{
    AppearanceViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    StyleHeading().Text(texts.colorStyle());
    ModeHeading().Text(texts.mode());
    for (const skerry::ColorStyle& style : skerry::ColorStyles())
    {
        AddStyle(style, hstring{style.name});
    }
    AddStyle(m_themes.CustomStyle(), texts.customStyle());
    ConnectCustomColors();
    for (const auto& [appearance, name] : {std::pair{skerry::Appearance::System, L"Windows"},
                                           std::pair{skerry::Appearance::Light, texts.light()},
                                           std::pair{skerry::Appearance::Dark, texts.dark()}})
    {
        AppearanceChoices().Children().Append(skerry::CreateChoiceButton(
            name, box_value(name), appearance == m_themes.CurrentAppearance(), m_errors,
            [&themes = m_themes, appearance] { themes.Choose(appearance); }));
    }
}

void AppearanceView::AddStyle(const skerry::ColorStyle& style, hstring const& name)
{
    StyleChoices().Children().Append(skerry::CreateChoiceButton(name, CreateSwatch(style, name),
                                                                &style == &m_themes.Style(), m_errors,
                                                                [weakSelf = get_weak(), &style] {
                                                                    if (const auto self = weakSelf.get())
                                                                    {
                                                                        self->m_themes.Choose(style);
                                                                        self->ShowCustomColors();
                                                                    }
                                                                }));
}

void AppearanceView::ConnectCustomColors()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    CustomColorsHint().Text(texts.customColorsHint());
    ContrastWarningText().Text(texts.lowContrast());
    ResetColorsButton().Content(box_value(hstring{texts.resetColors()}));
    AddColorButton(texts.primaryColor(), &skerry::CustomColors::primary);
    AddColorButton(texts.secondaryColor(), &skerry::CustomColors::secondary);
    AddColorButton(texts.textColor(), &skerry::CustomColors::text);
    AddColorButton(texts.subtextColor(), &skerry::CustomColors::subtext);
    ResetColorsButton().Click(Guarded([](AppearanceView& self, auto&&, auto&&) {
        self.m_themes.PickColors(self.IsDark(), skerry::StandardCustomColors(self.IsDark()));
        self.ShowCustomColors();
    }));
    ActualThemeChanged(Guarded([](AppearanceView& self, auto&&, auto&&) { self.ShowCustomColors(); }));
    Loaded(Guarded([](AppearanceView& self, auto&&, auto&&) { self.ShowCustomColors(); }));
}

void AppearanceView::AddColorButton(const wchar_t* name, uint32_t skerry::CustomColors::* color)
{
    ColorPicker picker;
    picker.IsMoreButtonVisible(false);
    picker.IsColorChannelTextInputVisible(false);
    picker.ColorChanged(Guarded([color](AppearanceView& self, auto&&, ColorChangedEventArgs const& args) {
        if (self.m_isShowingColors)
        {
            return;
        }
        const auto picked = args.NewColor();
        skerry::CustomColors colors = self.m_themes.PickedColors(self.IsDark());
        colors.*color = static_cast<uint32_t>(picked.R << 16 | picked.G << 8 | picked.B);
        self.m_themes.PickColors(self.IsDark(), colors);
        self.ShowCustomColors();
    }));
    Flyout flyout;
    flyout.FlyoutPresenterStyle(skerry::ThemeResource<Microsoft::UI::Xaml::Style>(L"PanelFlyoutStyle"));
    flyout.Content(picker);

    SolidColorBrush fill;
    Shapes::Ellipse dot;
    dot.Style(skerry::ThemeResource<Microsoft::UI::Xaml::Style>(L"ColorDotStyle"));
    dot.Fill(fill);
    TextBlock label;
    label.Text(name);
    label.VerticalAlignment(VerticalAlignment::Center);
    StackPanel content;
    content.Orientation(Orientation::Horizontal);
    content.Spacing(skerry::ThemeResource<double>(L"ToolbarTextSpacing"));
    content.Children().Append(dot);
    content.Children().Append(label);

    Button button;
    button.Style(skerry::ThemeResource<Microsoft::UI::Xaml::Style>(L"ColorButtonStyle"));
    button.Content(content);
    button.Flyout(flyout);
    Automation::AutomationProperties::SetName(button, name);
    ColorButtons().Children().Append(button);
    m_colorButtons.push_back({color, picker, fill});
}

void AppearanceView::ShowCustomColors()
{
    const bool isCustom = &m_themes.Style() == &m_themes.CustomStyle();
    CustomColorsPanel().Visibility(isCustom ? Visibility::Visible : Visibility::Collapsed);
    const skerry::CustomColors colors = m_themes.PickedColors(IsDark());
    m_isShowingColors = true;
    const auto finish = wil::scope_exit([&] { m_isShowingColors = false; });
    for (const ColorButton& button : m_colorButtons)
    {
        const uint32_t rgb = colors.*button.color;
        const Windows::UI::Color color{255, static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8),
                                       static_cast<uint8_t>(rgb)};
        button.fill.Color(color);
        if (button.picker.Color() != color)
        {
            button.picker.Color(color);
        }
    }
    const skerry::ColorPalette palette = skerry::CreatePalette(colors);
    const bool isReadable =
        std::ranges::all_of(skerry::TextBackgrounds(palette), [&](skerry::ColorValue background) {
            return skerry::Contrast(palette.textPrimary, background) >= skerry::TextContrast &&
                   skerry::Contrast(palette.textSecondary, background) >= skerry::TextContrast;
        });
    ContrastWarning().Visibility(isReadable ? Visibility::Collapsed : Visibility::Visible);
}

bool AppearanceView::IsDark()
{
    return ActualTheme() == ElementTheme::Dark;
}

} // namespace winrt::Skerry::implementation
