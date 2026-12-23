#pragma once

#include "SettingsView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/WheelScrolling.h"
#include "Themes/ThemeService.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/UpdateViewModel.h"

namespace winrt::Skerry::implementation
{

struct SettingsView : SettingsViewT<SettingsView>
{
    // What the page can do with the window around it.
    struct WindowActions
    {
        std::function<void()> closePage;
        // Shows a folder in place of this page.
        std::function<void(std::wstring folder)> openFolder;
        std::function<void()> closeProgram;
    };

    SettingsView(skerry::ThemeService& themes, skerry::WheelScrolling& scrolling, skerry::MenuOptions& menu,
                 skerry::UpdateViewModel& updates, skerry::ErrorReporter& errors, WindowActions window);
    ~SettingsView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    void ConnectScrollSpeed();
    void ShowScrollSpeed();
    void ConnectUpdates();
    void ShowUpdates();

    skerry::ThemeService& m_themes;
    skerry::WheelScrolling& m_scrolling;
    skerry::MenuOptions& m_menu;
    skerry::UpdateViewModel& m_updates;
    skerry::ErrorReporter& m_errors;
    WindowActions m_window;
    winrt::event_token m_updatesChanged;
};

} // namespace winrt::Skerry::implementation
