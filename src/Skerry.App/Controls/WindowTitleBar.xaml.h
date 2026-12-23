#pragma once

#include "WindowTitleBar.g.h"

namespace winrt::Skerry::implementation
{

struct WindowTitleBar : WindowTitleBarT<WindowTitleBar>
{
    WindowTitleBar() = default;

    hstring Title();
    void Title(hstring const& value);

    bool IsWindowMaximized() const noexcept;
    void IsWindowMaximized(bool value);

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
