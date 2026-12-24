#pragma once

#include "WindowTitleBar.g.h"

namespace winrt::Skerry::implementation
{

struct WindowTitleBar : WindowTitleBarT<WindowTitleBar>
{
    WindowTitleBar() = default;

    void InitializeComponent();

    hstring Title();
    void Title(hstring const& value);

    Microsoft::UI::Xaml::Media::ImageSource Logo();
    void Logo(Microsoft::UI::Xaml::Media::ImageSource const& value);

    bool IsTitleVisible();
    void IsTitleVisible(bool value);

    double TitleWidth();
    void TitleWidth(double value);

    bool IsWindowMaximized() const noexcept;
    void IsWindowMaximized(bool value);

    Microsoft::UI::Xaml::FrameworkElement Center();
    void Center(Microsoft::UI::Xaml::FrameworkElement const& value);

    Microsoft::UI::Xaml::FrameworkElement Tools();
    void Tools(Microsoft::UI::Xaml::FrameworkElement const& value);

private:
    bool m_isWindowMaximized{false};
};

} // namespace winrt::Skerry::implementation

namespace winrt::Skerry::factory_implementation
{

struct WindowTitleBar : WindowTitleBarT<WindowTitleBar, implementation::WindowTitleBar>
{
};

} // namespace winrt::Skerry::factory_implementation
