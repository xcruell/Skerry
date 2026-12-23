#include "pch.h"
#include "Controls/WindowTitleBar.xaml.h"
#if __has_include("WindowTitleBar.g.cpp")
#include "WindowTitleBar.g.cpp"
#endif

#include <winrt/Microsoft.UI.Xaml.Automation.h>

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
