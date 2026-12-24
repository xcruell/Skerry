#include "pch.h"
#include "Themes/ThemeService.h"

namespace skerry
{

namespace
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Media;

struct SolidColor
{
    const wchar_t* brush;
    ColorValue ColorPalette::* value;
};

constexpr SolidColor SolidColors[]{
    {L"WindowBackground", &ColorPalette::windowBackground},
    {L"Surface", &ColorPalette::surface},
    {L"SurfaceHover", &ColorPalette::surfaceHover},
    {L"TextPrimary", &ColorPalette::textPrimary},
    {L"TextSecondary", &ColorPalette::textSecondary},
    {L"Selection", &ColorPalette::selection},
    {L"Track", &ColorPalette::track},
    {L"PreviewPlate", &ColorPalette::previewPlate},
    {L"Accent", &ColorPalette::accent},
    {L"Danger", &ColorPalette::danger},
    {L"OnDanger", &ColorPalette::onDanger},
};

winrt::Windows::UI::Color ToColor(ColorValue value)
{
    return {value.alpha, value.red, value.green, value.blue};
}

template <typename Brush> Brush FindBrush(ResourceDictionary const& colors, const wchar_t* name)
{
    return colors.Lookup(winrt::box_value(name)).as<Brush>();
}

void SetGlow(ResourceDictionary const& colors, const wchar_t* name, ColorValue value)
{
    // New stops instead of new colors: RadialGradientBrush does not notice changes inside a stop.
    const auto stops = FindBrush<RadialGradientBrush>(colors, name).GradientStops();
    stops.Clear();
    const auto addStop = [&](ColorValue color, double offset) {
        GradientStop stop;
        stop.Color(ToColor(color));
        stop.Offset(offset);
        stops.Append(stop);
    };
    addStop(value, 0);
    // The same color, so that the light does not turn gray on its way out.
    value.alpha = 0;
    addStop(value, 1);
}

void Fill(ResourceDictionary const& colors, const ColorPalette& palette)
{
    for (const auto& [brush, value] : SolidColors)
    {
        FindBrush<SolidColorBrush>(colors, brush).Color(ToColor(palette.*value));
    }
    SetGlow(colors, L"WindowGlow", palette.windowGlow);
    SetGlow(colors, L"CornerGlow", palette.cornerGlow);
}

// Colors.xaml is merged into several dictionaries, and each of them has its own brushes.
void FillEverywhere(ResourceDictionary const& resources, const ColorStyle& style)
{
    const auto variants = resources.ThemeDictionaries();
    // "Default" is dark. "HighContrast" belongs to Windows and stays untouched.
    if (const auto dark = variants.TryLookup(winrt::box_value(L"Default")).try_as<ResourceDictionary>();
        dark && dark.HasKey(winrt::box_value(L"WindowGlow")))
    {
        Fill(dark, style.dark);
        Fill(variants.Lookup(winrt::box_value(L"Light")).as<ResourceDictionary>(), style.light);
    }
    for (const ResourceDictionary& merged : resources.MergedDictionaries())
    {
        FillEverywhere(merged, style);
    }
}

ElementTheme ToElementTheme(Appearance appearance)
{
    switch (appearance)
    {
    case Appearance::System:
        return ElementTheme::Default;
    case Appearance::Light:
        return ElementTheme::Light;
    case Appearance::Dark:
        return ElementTheme::Dark;
    }
    FAIL_FAST();
}

} // namespace

ThemeService::ThemeService(UserSettings& settings) : m_settings{settings}, m_style{&ColorStyles().front()}
{
    ComposeCustomStyle();
    for (const ColorStyle& style : ColorStyles())
    {
        if (style.id == m_settings.Current().colorStyle)
        {
            m_style = &style;
        }
    }
    if (m_customStyle.id == m_settings.Current().colorStyle)
    {
        m_style = &m_customStyle;
    }
    if (IsStyleRandom())
    {
        ChooseRandomStyle();
    }
    ApplyStyle();
}

void ThemeService::Connect(FrameworkElement const& windowContent)
{
    m_windowContents.push_back(windowContent);
    ApplyAppearance();
}

const ColorStyle& ThemeService::Style() const noexcept
{
    return *m_style;
}

Appearance ThemeService::CurrentAppearance() const noexcept
{
    return m_settings.Current().appearance;
}

void ThemeService::Choose(const ColorStyle& style)
{
    m_style = &style;
    m_settings.Change([&style](Settings& settings) { settings.colorStyle = style.id; });
    ApplyStyle();
}

void ThemeService::Choose(Appearance appearance)
{
    m_settings.Change([appearance](Settings& settings) { settings.appearance = appearance; });
    ApplyAppearance();
}

bool ThemeService::IsStyleRandom() const noexcept
{
    return m_settings.Current().usesRandomColorStyle;
}

void ThemeService::IsStyleRandom(bool isRandom)
{
    m_settings.Change([isRandom](Settings& settings) { settings.usesRandomColorStyle = isRandom; });
}

void ThemeService::ChooseRandomStyle()
{
    std::vector<const ColorStyle*> others;
    for (const ColorStyle& style : ColorStyles())
    {
        // The same style twice in a row would look as if nothing had happened.
        if (&style != m_style)
        {
            others.push_back(&style);
        }
    }
    std::random_device random;
    m_style = others.at(std::uniform_int_distribution<size_t>{0, others.size() - 1}(random));
    m_settings.Change([this](Settings& settings) { settings.colorStyle = m_style->id; });
}

const ColorStyle& ThemeService::CustomStyle() const noexcept
{
    return m_customStyle;
}

CustomColors ThemeService::PickedColors(bool isDark) const noexcept
{
    const Settings& settings = m_settings.Current();
    return (isDark ? settings.customDarkColors : settings.customLightColors)
        .value_or(StandardCustomColors(isDark));
}

void ThemeService::PickColors(bool isDark, const CustomColors& colors)
{
    m_settings.Change([&](Settings& settings) {
        (isDark ? settings.customDarkColors : settings.customLightColors) = colors;
    });
    ComposeCustomStyle();
    ApplyStyle();
}

void ThemeService::ComposeCustomStyle()
{
    m_customStyle = {.id = L"custom",
                     .name = L"Custom",
                     .dark = CreatePalette(PickedColors(true)),
                     .light = CreatePalette(PickedColors(false))};
}

void ThemeService::ApplyStyle() const
{
    FillEverywhere(Application::Current().Resources(), *m_style);
}

void ThemeService::ApplyAppearance() const
{
    for (const auto& content : m_windowContents)
    {
        if (const auto element = content.get())
        {
            element.RequestedTheme(ToElementTheme(CurrentAppearance()));
        }
    }
}

} // namespace skerry
