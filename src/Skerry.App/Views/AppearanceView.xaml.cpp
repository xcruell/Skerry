#include "pch.h"
#include "Views/AppearanceView.xaml.h"
#if __has_include("AppearanceView.g.cpp")
#include "AppearanceView.g.cpp"
#endif

#include "Controls/ChoiceButton.h"
#include "Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

namespace
{

// A circle with the two colors of the style, and its name below.
UIElement CreateSwatch(const skerry::ColorStyle& style)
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
    name.Text(style.name);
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
    for (const skerry::ColorStyle& style : skerry::ColorStyles())
    {
        StyleChoices().Children().Append(
            skerry::CreateChoiceButton(hstring{style.name}, CreateSwatch(style), &style == &m_themes.Style(),
                                       m_errors, [&themes = m_themes, &style] { themes.Choose(style); }));
    }
    for (const auto& [appearance, name] :
         {std::pair{skerry::Appearance::System, L"Windows"}, std::pair{skerry::Appearance::Light, L"Hell"},
          std::pair{skerry::Appearance::Dark, L"Dunkel"}})
    {
        AppearanceChoices().Children().Append(skerry::CreateChoiceButton(
            name, box_value(name), appearance == m_themes.CurrentAppearance(), m_errors,
            [&themes = m_themes, appearance] { themes.Choose(appearance); }));
    }
}

} // namespace winrt::Skerry::implementation
