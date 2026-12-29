#pragma once

namespace skerry
{

// What the user has written, without spaces around it.
[[nodiscard]] std::wstring TextIn(winrt::Microsoft::UI::Xaml::Controls::TextBox const& field);

} // namespace skerry
