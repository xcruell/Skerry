#pragma once

#include "Composition/UserSettings.h"
#include "Themes/ColorStyles.h"

namespace skerry
{

// The only place that changes colors. Knows the chosen color style and whether Skerry is light or dark, and
// remembers both in the settings. Use it only on the UI thread.
class ThemeService
{
public:
    explicit ThemeService(UserSettings& settings);
    ThemeService(const ThemeService&) = delete;
    ThemeService& operator=(const ThemeService&) = delete;

    // Makes the content of a window follow the chosen appearance. Colors reach it without this.
    void Connect(winrt::Microsoft::UI::Xaml::FrameworkElement const& windowContent);

    [[nodiscard]] const ColorStyle& Style() const noexcept;
    [[nodiscard]] Appearance CurrentAppearance() const noexcept;
    void Choose(const ColorStyle& style);
    void Choose(Appearance appearance);

private:
    void ApplyStyle() const;
    void ApplyAppearance() const;

    UserSettings& m_settings;
    const ColorStyle* m_style;
    std::vector<winrt::weak_ref<winrt::Microsoft::UI::Xaml::FrameworkElement>> m_windowContents;
};

} // namespace skerry
