#pragma once

#include "AppearanceView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/CollapsibleSections.h"
#include "Controls/ColorButton.h"
#include "Shell/FileChooser.h"
#include "Shell/FileLauncher.h"
#include "Themes/BackgroundImage.h"
#include "Themes/IconProvider.h"
#include "Themes/ThemeService.h"

namespace winrt::Skerry::implementation
{

struct AppearanceView : AppearanceViewT<AppearanceView>
{
    AppearanceView(skerry::ThemeService& themes, com_ptr<skerry::BackgroundImage> background,
                   const skerry::FileChooser& chooser, skerry::FileLauncher& launcher,
                   skerry::CollapsibleSections& sections, skerry::IconProvider& icons,
                   skerry::ErrorReporter& errors);
    ~AppearanceView();

    void InitializeComponent();

private:
    void AddStyle(const skerry::ColorStyle& style, hstring const& name);
    void ConnectThemes();
    // Glass is only blurred if Windows is set up for it.
    void ConnectGlassHint();
    void AddGlassSliders();
    void ShowGlassOptions();
    void ConnectCustomColors();
    void AddColorButton(const wchar_t* name, std::function<uint32_t(const skerry::CustomColors&)> read,
                        std::function<void(skerry::CustomColors&, uint32_t)> write);
    void ConnectImage();
    void AddShippedImages();
    void ShowImage();
    void ShowCustomColors();
    // Whether the page is dark at the moment, by choice or because Windows is.
    [[nodiscard]] bool IsDark();

    std::vector<std::pair<std::function<uint32_t(const skerry::CustomColors&)>, skerry::ColorButton>>
        m_colorButtons;

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Colors", std::move(function));
    }

    skerry::ThemeService& m_themes;
    com_ptr<skerry::BackgroundImage> m_background;
    const skerry::FileChooser& m_chooser;
    skerry::FileLauncher& m_launcher;
    skerry::CollapsibleSections& m_sections;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    event_token m_backgroundChanged;
};

} // namespace winrt::Skerry::implementation
