#include "pch.h"
#include "Views/AppearanceView.xaml.h"
#if __has_include("AppearanceView.g.cpp")
#include "AppearanceView.g.cpp"
#endif

#include "Composition/UiThread.h"
#include "Controls/ChoiceButton.h"
#include "Controls/InstantToolTip.h"
#include "Controls/SettingsCard.h"
#include "Controls/SwitchButton.h"
#include "Controls/ValueSlider.h"
#include "Domain/FileAddress.h"
#include "Language/Language.h"
#include "Platform/ShippedBackgrounds.h"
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

// A small version of an image, and its name below.
UIElement CreateImageTile(const skerry::ShippedBackground& image, double scale)
{
    const double width = skerry::ThemeResource<double>(L"BackgroundTileWidth");
    Imaging::BitmapImage source;
    // Loads only as many pixels as are visible.
    source.DecodePixelWidth(static_cast<int32_t>(std::lround(width * scale)));
    source.UriSource(Windows::Foundation::Uri{skerry::FileAddress(image.path.wstring())});
    ImageBrush picture;
    picture.ImageSource(source);
    picture.Stretch(Stretch::UniformToFill);
    Border frame;
    frame.Width(width);
    frame.Height(skerry::ThemeResource<double>(L"BackgroundTileHeight"));
    frame.CornerRadius(skerry::ThemeResource<CornerRadius>(L"ControlRadius"));
    frame.Background(picture);

    TextBlock name;
    name.Text(image.name);
    name.HorizontalAlignment(HorizontalAlignment::Center);

    StackPanel tile;
    tile.Spacing(skerry::ThemeResource<double>(L"SwatchSpacing"));
    tile.Children().Append(frame);
    tile.Children().Append(name);
    return tile;
}

} // namespace

AppearanceView::AppearanceView(skerry::ThemeService& themes, com_ptr<skerry::BackgroundImage> background,
                               const skerry::FileChooser& chooser, skerry::FileLauncher& launcher,
                               skerry::CollapsibleSections& sections, skerry::IconProvider& icons,
                               skerry::ErrorReporter& errors)
    : m_themes{themes}, m_background{std::move(background)}, m_chooser{chooser}, m_launcher{launcher},
      m_sections{sections}, m_icons{icons}, m_errors{errors}
{
}

AppearanceView::~AppearanceView()
{
    m_background->Changed(m_backgroundChanged);
}

void AppearanceView::InitializeComponent()
{
    AppearanceViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    ConnectThemes();
    m_sections.Connect(StyleHeading(), texts.colorStyle(), L"settings.colorStyle", StyleContent());
    m_sections.Connect(ModeHeading(), texts.mode(), L"settings.mode", AppearanceChoices());
    RandomStyleHost().Child(
        skerry::CreateSwitchButton(texts.randomStyle(), m_themes.IsStyleRandom(), m_errors,
                                   [&themes = m_themes](bool isOn) { themes.IsStyleRandom(isOn); }));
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
    ConnectImage();
}

void AppearanceView::ConnectThemes()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    m_sections.Connect(ThemeHeading(), texts.theme(), L"settings.theme", ThemeContent());
    for (const skerry::WindowTheme& theme : skerry::WindowThemes())
    {
        const hstring name{(texts.*theme.name)()};
        ThemeChoices().Children().Append(skerry::CreateChoiceButton(
            name, box_value(name), &theme == &m_themes.Theme(), m_errors, [weakSelf = get_weak(), &theme] {
                if (const auto self = weakSelf.get())
                {
                    self->m_themes.Choose(theme);
                    self->ShowCustomColors();
                    self->ShowGlassOptions();
                }
            }));
    }
    ConnectGlassHint();
    AddGlassSliders();
    ShowGlassOptions();
}

void AppearanceView::ConnectGlassHint()
{
    const hstring hint{skerry::CurrentTexts().glassHint()};
    GlassHintIcon().Source(m_icons.Get(skerry::Icon::Warning));
    Automation::AutomationProperties::SetName(GlassHintButton(), hint);
    TextBlock text;
    text.Text(hint);
    text.TextWrapping(TextWrapping::Wrap);
    ToolTip toolTip;
    toolTip.Content(text);
    ToolTipService::SetToolTip(GlassHintButton(), toolTip);
    skerry::ShowInstantly(toolTip, GlassHintButton(), m_errors);
    GlassHintButton().Click(Guarded([](AppearanceView& self, auto&&, auto&&) {
        self.m_launcher.Open(L"ms-settings:colors", [dispatcher = self.DispatcherQueue(),
                                                     &errors = self.m_errors](skerry::FileError error) {
            skerry::PostToUiThread(dispatcher, [&errors, error = std::move(error)] {
                errors.Report(L"Windows", error.Message());
            });
        });
    }));
}

void AppearanceView::AddGlassSliders()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto add = [this](const wchar_t* name, double minimum, double maximum,
                            double skerry::GlassLook::* value,
                            void (skerry::ThemeService::*change)(std::optional<double>)) {
        const auto write = [weakSelf = get_weak(), change](std::optional<double> chosen) {
            if (const auto self = weakSelf.get())
            {
                (self->m_themes.*change)(chosen);
                self->ShowCustomColors();
            }
        };
        const skerry::ValueSlider slider{
            {.name = name,
             .unit = L"%",
             .factor = 100,
             .minimum = minimum,
             .maximum = maximum,
             .step = skerry::ThemeResource<double>(L"SizeSliderStep"),
             .read = [&themes = m_themes, value] { return themes.Glass().*value; },
             .write = write,
             .reset = [write] { write(std::nullopt); }},
            m_errors};
        GlassOptions().Children().Append(slider.Element());
    };
    using skerry::GlassLook;
    using skerry::ThemeService;
    add(texts.glassClarity(), GlassLook::LowestClarity, GlassLook::HighestClarity, &GlassLook::clarity,
        &ThemeService::GlassClarity);
    add(texts.glassBlur(), GlassLook::LowestBlur, GlassLook::HighestBlur, &GlassLook::blur,
        &ThemeService::GlassBlur);
    skerry::AddHint(GlassOptions(), texts.clearGlassHint());
}

void AppearanceView::ShowGlassOptions()
{
    const auto visibility = m_themes.Theme().isClear ? Visibility::Visible : Visibility::Collapsed;
    GlassHintButton().Visibility(visibility);
    GlassOptions().Visibility(visibility);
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
    using skerry::CustomColors;
    const auto add = [this](const wchar_t* name, uint32_t CustomColors::* color) {
        AddColorButton(
            name, [color](const CustomColors& colors) { return colors.*color; },
            [color](CustomColors& colors, uint32_t picked) { colors.*color = picked; });
    };
    add(texts.primaryColor(), &CustomColors::primary);
    AddColorButton(
        texts.secondAccentColor(),
        [](const CustomColors& colors) { return colors.second.value_or(colors.primary); },
        [](CustomColors& colors, uint32_t picked) { colors.second = picked; });
    add(texts.secondaryColor(), &CustomColors::background);
    add(texts.textColor(), &CustomColors::text);
    add(texts.subtextColor(), &CustomColors::subtext);
    ResetColorsButton().Click(Guarded([](AppearanceView& self, auto&&, auto&&) {
        self.m_themes.PickColors(self.IsDark(), skerry::StandardCustomColors(self.IsDark()));
        self.ShowCustomColors();
    }));
    ActualThemeChanged(Guarded([](AppearanceView& self, auto&&, auto&&) { self.ShowCustomColors(); }));
    Loaded(Guarded([](AppearanceView& self, auto&&, auto&&) { self.ShowCustomColors(); }));
}

void AppearanceView::AddColorButton(const wchar_t* name,
                                    std::function<uint32_t(const skerry::CustomColors&)> read,
                                    std::function<void(skerry::CustomColors&, uint32_t)> write)
{
    skerry::ColorButton button{
        name, m_errors, [weakSelf = get_weak(), write = std::move(write)](uint32_t picked) {
            if (const auto self = weakSelf.get())
            {
                skerry::CustomColors colors = self->m_themes.PickedColors(self->IsDark());
                write(colors, picked);
                self->m_themes.PickColors(self->IsDark(), colors);
                self->ShowCustomColors();
            }
        }};
    ColorButtons().Children().Append(button.Element());
    m_colorButtons.emplace_back(std::move(read), std::move(button));
}

void AppearanceView::ShowCustomColors()
{
    const bool isCustom = &m_themes.Style() == &m_themes.CustomStyle();
    CustomColorsPanel().Visibility(isCustom ? Visibility::Visible : Visibility::Collapsed);
    const skerry::CustomColors colors = m_themes.PickedColors(IsDark());
    for (const auto& [read, button] : m_colorButtons)
    {
        button.Show(read(colors));
    }
    // Glass that is clearer than the standard has a hint of its own.
    skerry::GlassLook look = m_themes.Glass();
    look.clarity = std::min(look.clarity, skerry::GlassLook{}.clarity);
    const skerry::WindowTheme theme = skerry::Adjust(m_themes.Theme(), look);
    const auto themed = skerry::ApplyTheme(theme, skerry::CreatePalette(colors), IsDark());
    const bool isReadable =
        std::ranges::all_of(skerry::TextBackgrounds(theme, themed), [&](skerry::ColorValue background) {
            return skerry::Contrast(themed.colors.textPrimary, background) >= skerry::TextContrast &&
                   skerry::Contrast(themed.colors.textSecondary, background) >= skerry::TextContrast;
        });
    ContrastWarning().Visibility(isReadable ? Visibility::Collapsed : Visibility::Visible);
}

void AppearanceView::ConnectImage()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    m_sections.Connect(ImageHeading(), texts.backgroundImage(), L"settings.image", ImageContent());
    // They need the scale of the screen, which is unknown until then.
    ShippedImages().Loaded(Guarded([](AppearanceView& self, auto&&, auto&&) { self.AddShippedImages(); }));
    ChooseImageButton().Content(box_value(hstring{texts.chooseImage()}));
    RemoveImageButton().Content(box_value(hstring{texts.removeImage()}));
    ChooseImageButton().Click(Guarded([](AppearanceView& self, auto&&, auto&&) {
        self.m_chooser.Choose(skerry::ChoiceKind::Image, [background = make_weak(self.m_background),
                                                          dispatcher = self.DispatcherQueue(),
                                                          &errors = self.m_errors](std::wstring path) {
            skerry::PostToUiThread(dispatcher, [background, &errors, path = std::move(path)] {
                if (const auto target = background.get())
                {
                    errors.Guard(L"Background image", [&] { target->Path(path); });
                }
            });
        });
    }));
    RemoveImageButton().Click(
        Guarded([](AppearanceView& self, auto&&, auto&&) { self.m_background->Path({}); }));

    constexpr double Percent = 100;
    const skerry::ValueSlider opacity{
        {.name = texts.imageOpacity(),
         .unit = L"%",
         .factor = Percent,
         .minimum = skerry::BackgroundImage::LowestOpacity,
         .maximum = 1,
         .step = skerry::ThemeResource<double>(L"SizeSliderStep"),
         .read = [background = m_background] { return background->Opacity(); },
         .write = [background = m_background](double value) { background->Opacity(value); },
         .reset = [background = m_background] { background->ResetOpacity(); }},
        m_errors};
    ImageOptions().Children().Append(opacity.Element());
    std::vector<skerry::SettingChoice> areas;
    for (const auto& [area, name] : {std::pair{skerry::ImageArea::Window, texts.wholeWindow()},
                                     std::pair{skerry::ImageArea::Content, texts.onlyContent()}})
    {
        areas.push_back({name, m_background->Area() == area,
                         [background = m_background, area] { background->Area(area); }});
    }
    skerry::AddChoices(ImageOptions(), texts.imageArea(), std::move(areas), m_errors);
    m_backgroundChanged = m_background->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Background image", [&] { self->ShowImage(); });
        }
    });
    ShowImage();
}

void AppearanceView::AddShippedImages()
{
    if (ShippedImages().Children().Size() > 0)
    {
        return;
    }
    const double scale = XamlRoot().RasterizationScale();
    for (const skerry::ShippedBackground& image :
         skerry::FindShippedBackgrounds(skerry::BackgroundDirectory()))
    {
        const auto button = skerry::CreateChoiceButton(
            hstring{image.name}, CreateImageTile(image, scale), image.setting == m_background->Path(),
            m_errors, [background = m_background, setting = image.setting] { background->Path(setting); });
        button.Width(std::numeric_limits<double>::quiet_NaN());
        button.Tag(box_value(image.setting));
        ShippedImages().Children().Append(button);
    }
}

void AppearanceView::ShowImage()
{
    for (const auto& child : ShippedImages().Children())
    {
        const auto button = child.as<RadioButton>();
        button.IsChecked(unbox_value<hstring>(button.Tag()) == m_background->Path());
    }
    const std::wstring& setting = m_background->Path();
    const std::wstring path = skerry::ResolveBackground(setting, skerry::BackgroundDirectory()).wstring();
    const bool isShipped = path != setting;
    const std::wstring& problem = m_background->Problem();
    ImageText().Text(path.empty()      ? std::wstring{skerry::CurrentTexts().noImage()}
                     : problem.empty() ? (isShipped ? std::filesystem::path{path}.stem().wstring() : path)
                                       : path + L"\n" + problem);
    const auto visibility = path.empty() ? Visibility::Collapsed : Visibility::Visible;
    RemoveImageButton().Visibility(visibility);
    ImageOptions().Visibility(visibility);
}

bool AppearanceView::IsDark()
{
    return ActualTheme() == ElementTheme::Dark;
}

} // namespace winrt::Skerry::implementation
