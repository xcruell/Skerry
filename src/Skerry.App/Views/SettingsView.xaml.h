#pragma once

#include "SettingsView.g.h"

#include "Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Controls/WheelScrolling.h"
#include "Themes/ThemeService.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/SidebarViewModel.h"
#include "ViewModels/UpdateViewModel.h"

namespace winrt::Skerry::implementation
{

struct SettingsView : SettingsViewT<SettingsView>
{
    // What the page can do with the window around it.
    struct WindowActions
    {
        std::function<void()> closePage;
        std::function<void(std::wstring folder)> openFolder;
        std::function<void()> closeProgram;
    };

    SettingsView(skerry::UserSettings& settings, skerry::ThemeService& themes,
                 com_ptr<skerry::SidebarViewModel> sidebar, skerry::WheelScrolling& scrolling,
                 skerry::MenuOptions& menu, skerry::UpdateViewModel& updates, skerry::ErrorReporter& errors,
                 WindowActions window);
    ~SettingsView();

    void InitializeComponent();

private:
    void ShowTexts();
    void ShowLanguages();
    void ConnectScrollSpeed();
    void ShowScrollSpeed();
    void ConnectUpdates();
    void ShowUpdates();

    skerry::UserSettings& m_settings;
    skerry::ThemeService& m_themes;
    com_ptr<skerry::SidebarViewModel> m_sidebar;
    skerry::WheelScrolling& m_scrolling;
    skerry::MenuOptions& m_menu;
    skerry::UpdateViewModel& m_updates;
    skerry::ErrorReporter& m_errors;
    WindowActions m_window;
    winrt::event_token m_updatesChanged;
};

} // namespace winrt::Skerry::implementation
