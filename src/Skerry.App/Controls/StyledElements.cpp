#include "pch.h"
#include "Controls/StyledElements.h"

#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

TextBlock CreateText(std::wstring_view text, const wchar_t* style)
{
    TextBlock block;
    block.Style(ThemeResource<Style>(style));
    block.Text(text);
    return block;
}

Image CreateIcon(Media::ImageSource const& source, const wchar_t* size)
{
    Image image;
    image.Source(source);
    image.Width(ThemeResource<double>(size));
    image.Height(ThemeResource<double>(size));
    return image;
}

TextBox AddField(Panel const& panel, const wchar_t* name, const std::wstring& text)
{
    TextBox field;
    field.Style(ThemeResource<Style>(L"DialogFieldStyle"));
    field.Text(text);
    field.SelectAll();
    Automation::AutomationProperties::SetName(field, name);
    panel.Children().Append(CreateText(name, L"LookHeadingStyle"));
    panel.Children().Append(field);
    return field;
}

} // namespace skerry
