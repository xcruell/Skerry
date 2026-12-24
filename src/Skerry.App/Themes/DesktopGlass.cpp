#include "pch.h"
#include "Themes/DesktopGlass.h"

#include "Composition/UiThread.h"
#include "ViewModels/ThumbnailBitmap.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Microsoft::UI::Windowing::AppWindow;

namespace
{

constexpr const wchar_t* ErrorContext = L"Glass";

constexpr size_t BytesPerPixel = 4;

bool HasOneColor(const Thumbnail& picture)
{
    // Differences that nobody notices.
    constexpr int Tolerance = 12;
    for (size_t channel = 0; channel < 3; ++channel)
    {
        uint8_t darkest = 255;
        uint8_t brightest = 0;
        for (size_t index = channel; index < picture.pixels.size(); index += BytesPerPixel)
        {
            darkest = std::min(darkest, picture.pixels[index]);
            brightest = std::max(brightest, picture.pixels[index]);
        }
        if (brightest - darkest > Tolerance)
        {
            return false;
        }
    }
    return true;
}

// Large, soft spots of light.
Thumbnail AddLights(Thumbnail picture, const std::array<ColorValue, 2>& lights)
{
    struct Spot
    {
        // Relative to the width and height of the picture.
        double x;
        double y;
        double radius;
        size_t light;
    };
    constexpr Spot Spots[]{
        {0.12, 0.15, 0.24, 0}, {0.62, 0.05, 0.18, 1}, {0.9, 0.55, 0.22, 0}, {0.35, 0.95, 0.24, 1}};
    for (int y = 0; y < picture.size.height; ++y)
    {
        for (int x = 0; x < picture.size.width; ++x)
        {
            uint8_t* const pixel =
                &picture.pixels[(static_cast<size_t>(y) * picture.size.width + x) * BytesPerPixel];
            ColorValue color{255, pixel[2], pixel[1], pixel[0]};
            for (const Spot& spot : Spots)
            {
                const double distance =
                    std::hypot(x - spot.x * picture.size.width, y - spot.y * picture.size.height) /
                    (spot.radius * picture.size.width);
                ColorValue light = lights[spot.light];
                light.alpha = static_cast<uint8_t>(std::lround(255 * std::exp(-distance * distance)));
                color = Blend(light, color);
            }
            pixel[0] = color.blue;
            pixel[1] = color.green;
            pixel[2] = color.red;
        }
    }
    return picture;
}

Thumbnail Tint(Thumbnail picture, const GlassMaterial& glass)
{
    for (size_t index = 0; index < picture.pixels.size(); index += BytesPerPixel)
    {
        uint8_t* const pixel = &picture.pixels[index];
        const ColorValue color = SeeThrough(glass, {255, pixel[2], pixel[1], pixel[0]});
        pixel[0] = color.blue;
        pixel[1] = color.green;
        pixel[2] = color.red;
    }
    return picture;
}

} // namespace

DesktopGlass::DesktopGlass(AppWindow window, winrt::com_ptr<WindowBackdrop> backdrop, Canvas layer,
                           const DesktopWallpaper& wallpaper, ErrorReporter& errors)
    : m_window{std::move(window)}, m_backdrop{std::move(backdrop)}, m_layer{std::move(layer)},
      m_wallpaper{wallpaper}, m_errors{errors},
      m_contrast{winrt::Microsoft::UI::System::ThemeSettings::CreateForWindowId(m_window.Id())}
{
    ObserveWindow();
}

void DesktopGlass::Disconnect()
{
    m_loaded.revoke();
    m_scaleChanged.revoke();
    m_window.Changed(m_windowChanged);
    m_windowsSettings.AdvancedEffectsEnabledChanged(m_effectsChanged);
}

void DesktopGlass::ObserveWindow()
{
    m_windowChanged = m_window.Changed([this](auto&&, auto&& args) {
        if (args.DidPositionChange())
        {
            m_errors.Guard(ErrorContext, [&] { Arrange(); });
        }
    });
    // Arrives on another thread.
    m_effectsChanged = m_windowsSettings.AdvancedEffectsEnabledChanged(
        [weakSelf = get_weak(), dispatcher = m_layer.DispatcherQueue()](auto&&, auto&&) {
            PostToUiThread(dispatcher, [weakSelf] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] { self->Refresh(); });
                }
            });
        });
    m_loaded = m_layer.Loaded(winrt::auto_revoke, [this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            m_scaleChanged = m_layer.XamlRoot().Changed(winrt::auto_revoke, [this](auto&&, auto&&) {
                m_errors.Guard(ErrorContext, [&] { Arrange(); });
            });
            Arrange();
        });
    });
}

void DesktopGlass::Show(const std::optional<GlassMaterial>& glass, const std::array<ColorValue, 2>& lights)
{
    m_glass = glass;
    m_lights = lights;
    Refresh();
}

void DesktopGlass::Refresh()
{
    // The contrast mode of Windows has colors of its own that must stay as they are.
    const bool isVisible = m_glass && !m_contrast.HighContrast();
    const bool canBlur = m_windowsSettings.AdvancedEffectsEnabled();
    m_backdrop->Show(isVisible && canBlur ? m_glass : std::nullopt);
    if (isVisible && !canBlur)
    {
        ShowPicture();
        return;
    }
    m_layer.Visibility(Visibility::Collapsed);
}

void DesktopGlass::ShowPicture()
{
    // Until the picture is loaded, and next to it.
    const ColorValue empty = SeeThrough(*m_glass, m_glass->tint);
    m_layer.Background(Media::SolidColorBrush{{255, empty.red, empty.green, empty.blue}});
    m_layer.Visibility(Visibility::Visible);
    Paint();
    m_wallpaper.Read(m_description, [weakSelf = get_weak(), dispatcher = m_layer.DispatcherQueue()](
                                        DesktopWallpaper::Picture picture) {
        PostToUiThread(dispatcher, [weakSelf, picture = std::move(picture)] {
            const auto self = weakSelf.get();
            if (!self)
            {
                return;
            }
            self->m_errors.Guard(ErrorContext, [&] {
                self->m_description = picture.description;
                self->m_desktops.clear();
                self->m_layer.Children().Clear();
                for (const BlurredDesktop& desktop : picture.desktops)
                {
                    Image image;
                    image.Stretch(Media::Stretch::Fill);
                    self->m_layer.Children().Append(image);
                    self->m_desktops.push_back({desktop, image});
                }
                self->Paint();
                self->Arrange();
            });
        });
    });
}

void DesktopGlass::Paint()
{
    if (m_glass)
    {
        for (const Desktop& desktop : m_desktops)
        {
            const Thumbnail& picture = desktop.blurred.picture;
            const Thumbnail behind = HasOneColor(picture) ? AddLights(picture, m_lights) : picture;
            desktop.image.Source(CreateBitmap(Tint(behind, *m_glass)));
        }
    }
}

void DesktopGlass::Arrange() const
{
    if (!m_layer.XamlRoot())
    {
        return;
    }
    const double scale = m_layer.XamlRoot().RasterizationScale();
    // A maximized window begins a few pixels further inside. Nobody can see that in a blurred picture.
    const auto window = m_window.Position();
    for (const Desktop& desktop : m_desktops)
    {
        const ScreenArea& monitor = desktop.blurred.monitor;
        Canvas::SetLeft(desktop.image, (monitor.left - window.X) / scale);
        Canvas::SetTop(desktop.image, (monitor.top - window.Y) / scale);
        desktop.image.Width(monitor.width / scale);
        desktop.image.Height(monitor.height / scale);
    }
}

} // namespace skerry
