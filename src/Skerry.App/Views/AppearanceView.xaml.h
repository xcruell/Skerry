#pragma once

#include "AppearanceView.g.h"

#include "Composition/ErrorReporter.h"
#include "Themes/ThemeService.h"

namespace winrt::Skerry::implementation
{

struct AppearanceView : AppearanceViewT<AppearanceView>
{
    AppearanceView(skerry::ThemeService& themes, skerry::ErrorReporter& errors);

    void InitializeComponent();

private:
    void AddStyle(const skerry::ColorStyle& style, hstring const& name);
    void ConnectCustomColors();
    void AddColorButton(const wchar_t* name, uint32_t skerry::CustomColors::* color);
    void ShowCustomColors();
    // Whether the page is dark at the moment, by choice or because Windows is.
    [[nodiscard]] bool IsDark();

    // A button that opens the choice of one color, and the circle on it that shows this color.
    struct ColorButton
    {
        uint32_t skerry::CustomColors::* color;
        Microsoft::UI::Xaml::Controls::ColorPicker picker;
        Microsoft::UI::Xaml::Media::SolidColorBrush fill;
    };
    std::vector<ColorButton> m_colorButtons;
    // Showing a color in the picker must not count as picking it.
    bool m_isShowingColors{};

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Colors", std::move(function));
    }

    skerry::ThemeService& m_themes;
    skerry::ErrorReporter& m_errors;
};

} // namespace winrt::Skerry::implementation
