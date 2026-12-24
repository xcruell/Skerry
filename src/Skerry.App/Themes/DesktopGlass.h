#pragma once

#include <winrt/Microsoft.UI.System.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Windows.UI.ViewManagement.h>

#include "Composition/ErrorReporter.h"
#include "Shell/DesktopWallpaper.h"
#include "Themes/WindowBackdrop.h"

namespace skerry
{

// Makes a window look like glass with the desktop behind it. Windows blurs what lies behind a window only
// while its transparency effects are turned on. Without them, the glass shows the blurred background picture
// of the desktop instead. Use it only on the UI thread.
class DesktopGlass : public winrt::implements<DesktopGlass, winrt::Windows::Foundation::IInspectable>
{
public:
    // layer lies behind the whole content of the window.
    DesktopGlass(winrt::Microsoft::UI::Windowing::AppWindow window, winrt::com_ptr<WindowBackdrop> backdrop,
                 winrt::Microsoft::UI::Xaml::Controls::Canvas layer, const DesktopWallpaper& wallpaper,
                 ErrorReporter& errors);

    // Empty: no glass. The content then has to cover the window itself. lights shine behind the glass where
    // the picture has only one color, because nobody could see there that it is glass.
    void Show(const std::optional<GlassMaterial>& glass, const std::array<ColorValue, 2>& lights);
    // Something in Windows may have changed: its settings, the picture, or the monitors.
    void Refresh();
    // To be called when the window closes.
    void Disconnect();

private:
    struct Desktop
    {
        BlurredDesktop blurred;
        winrt::Microsoft::UI::Xaml::Controls::Image image{nullptr};
    };

    void ObserveWindow();
    void ShowPicture();
    void Paint();
    // The picture stays in its place on the desktop while the window moves.
    void Arrange() const;

    winrt::Microsoft::UI::Windowing::AppWindow m_window;
    winrt::com_ptr<WindowBackdrop> m_backdrop;
    winrt::Microsoft::UI::Xaml::Controls::Canvas m_layer;
    const DesktopWallpaper& m_wallpaper;
    ErrorReporter& m_errors;
    winrt::Windows::UI::ViewManagement::UISettings m_windowsSettings;
    winrt::Microsoft::UI::System::ThemeSettings m_contrast{nullptr};
    std::optional<GlassMaterial> m_glass;
    std::array<ColorValue, 2> m_lights{};
    std::wstring m_description;
    std::vector<Desktop> m_desktops;
    winrt::event_token m_windowChanged;
    winrt::event_token m_effectsChanged;
    winrt::Microsoft::UI::Xaml::FrameworkElement::Loaded_revoker m_loaded;
    winrt::Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_scaleChanged;
};

} // namespace skerry
