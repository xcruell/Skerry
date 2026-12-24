#pragma once

#include "Composition/UserSettings.h"
#include "Themes/DesktopGlass.h"
#include "Themes/WindowThemes.h"

namespace skerry
{

// The only place that changes colors. Knows the chosen color style and whether Skerry is light or dark, and
// remembers both in the settings. Use it only on the UI thread.
class ThemeService
{
public:
    explicit ThemeService(UserSettings& settings, ErrorReporter& errors);
    ThemeService(const ThemeService&) = delete;
    ThemeService& operator=(const ThemeService&) = delete;

    // Makes the content of a window follow the chosen appearance. Colors reach it without this. decorations
    // are parts of it that lie in front of the panes, or behind them if the theme is clear. glass is the one
    // of the window.
    void Connect(winrt::Microsoft::UI::Xaml::FrameworkElement const& windowContent,
                 std::vector<winrt::Microsoft::UI::Xaml::UIElement> decorations,
                 winrt::com_ptr<DesktopGlass> glass);

    // One of WindowThemes().
    [[nodiscard]] const WindowTheme& Theme() const noexcept;
    void Choose(const WindowTheme& theme);

    [[nodiscard]] const ColorStyle& Style() const noexcept;
    [[nodiscard]] Appearance CurrentAppearance() const noexcept;
    // style is one of ColorStyles(), or CustomStyle().
    void Choose(const ColorStyle& style);
    void Choose(Appearance appearance);

    // Whether every start takes another color style. Light or dark stays as it is.
    [[nodiscard]] bool IsStyleRandom() const noexcept;
    void IsStyleRandom(bool isRandom);

    // The colors that the user has picked, separately for dark and light.
    [[nodiscard]] const ColorStyle& CustomStyle() const noexcept;
    [[nodiscard]] CustomColors PickedColors(bool isDark) const noexcept;
    void PickColors(bool isDark, const CustomColors& colors);

private:
    void ComposeCustomStyle();
    void ChooseRandomStyle();
    void ApplyStyle() const;
    void ApplyAppearance() const;
    void ArrangeDecorations() const;
    void ShowDesktop() const;

    UserSettings& m_settings;
    ErrorReporter& m_errors;
    ColorStyle m_customStyle;
    // Points to m_customStyle or to one of ColorStyles().
    const ColorStyle* m_style;
    // One of WindowThemes().
    const WindowTheme* m_theme;
    std::vector<winrt::weak_ref<winrt::Microsoft::UI::Xaml::FrameworkElement>> m_windowContents;
    std::vector<winrt::weak_ref<winrt::Microsoft::UI::Xaml::UIElement>> m_decorations;
    winrt::com_ptr<DesktopGlass> m_glass;
};

} // namespace skerry
