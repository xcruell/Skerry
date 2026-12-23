#pragma once

#include "AppearanceView.g.h"

#include "Composition/ErrorReporter.h"
#include "Themes/ThemeService.h"

namespace winrt::Skerry::implementation
{

struct AppearanceView : AppearanceViewT<AppearanceView>
{
    AppearanceView(skerry::ThemeService& themes, skerry::ErrorReporter& errors);

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    skerry::ThemeService& m_themes;
    skerry::ErrorReporter& m_errors;
};

} // namespace winrt::Skerry::implementation
