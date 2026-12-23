#pragma once

#include "SettingsView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/WheelScrolling.h"
#include "Themes/ThemeService.h"
#include "ViewModels/MenuOptions.h"

namespace winrt::Skerry::implementation
{

struct SettingsView : SettingsViewT<SettingsView>
{
    // openFolder shows a folder in place of this page.
    SettingsView(skerry::ThemeService& themes, skerry::WheelScrolling& scrolling, skerry::MenuOptions& menu,
                 skerry::ErrorReporter& errors, std::function<void()> close,
                 std::function<void(std::wstring folder)> openFolder);

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    void ConnectScrollSpeed();
    void ShowScrollSpeed();

    skerry::ThemeService& m_themes;
    skerry::WheelScrolling& m_scrolling;
    skerry::MenuOptions& m_menu;
    skerry::ErrorReporter& m_errors;
    std::function<void()> m_close;
    std::function<void(std::wstring folder)> m_openFolder;
};

} // namespace winrt::Skerry::implementation
