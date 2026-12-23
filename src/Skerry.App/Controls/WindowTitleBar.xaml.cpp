#include "pch.h"
#include "Controls/WindowTitleBar.xaml.h"
#if __has_include("WindowTitleBar.g.cpp")
#include "WindowTitleBar.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

hstring WindowTitleBar::Title()
{
    return TitleText().Text();
}

void WindowTitleBar::Title(hstring const& value)
{
    TitleText().Text(value);
}

FrameworkElement WindowTitleBar::Center()
{
    return CenterHost().Child().try_as<FrameworkElement>();
}

void WindowTitleBar::Center(FrameworkElement const& value)
{
    CenterHost().Child(value);
}

FrameworkElement WindowTitleBar::Tools()
{
    return ToolsHost().Child().try_as<FrameworkElement>();
}

void WindowTitleBar::Tools(FrameworkElement const& value)
{
    ToolsHost().Child(value);
}

bool WindowTitleBar::IsWindowMaximized() const noexcept
{
    return m_isWindowMaximized;
}

void WindowTitleBar::IsWindowMaximized(bool value)
{
    m_isWindowMaximized = value;
    MaximizeGlyph().Visibility(value ? Visibility::Collapsed : Visibility::Visible);
    RestoreGlyph().Visibility(value ? Visibility::Visible : Visibility::Collapsed);
    Automation::AutomationProperties::SetName(MaximizeButton(), value ? L"Verkleinern" : L"Maximieren");
}

} // namespace winrt::Skerry::implementation
