#include "pch.h"
#include "Views/FieldText.h"

namespace skerry
{

std::wstring TextIn(winrt::Microsoft::UI::Xaml::Controls::TextBox const& field)
{
    const std::wstring text{field.Text()};
    constexpr const wchar_t* Space = L" \t\r\n";
    const size_t start = text.find_first_not_of(Space);
    return start == std::wstring::npos ? std::wstring{}
                                       : text.substr(start, text.find_last_not_of(Space) - start + 1);
}

} // namespace skerry
