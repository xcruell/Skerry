#include "pch.h"
#include "ViewModels/CloudEntryViewModel.h"
#if __has_include("CloudEntryViewModel.g.cpp")
#include "CloudEntryViewModel.g.cpp"
#endif

#include "Slipway/Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

CloudEntryViewModel::CloudEntryViewModel(skerry::CloudEntry entry, Media::ImageSource icon)
    : m_entry{std::move(entry)}, m_icon{std::move(icon)}
{
}

const skerry::CloudEntry& CloudEntryViewModel::Entry() const noexcept
{
    return m_entry;
}

hstring CloudEntryViewModel::Name() const
{
    return hstring{m_entry.place.name};
}

hstring CloudEntryViewModel::Path() const
{
    return hstring{m_entry.place.path};
}

Media::ImageSource CloudEntryViewModel::Icon() const
{
    return m_icon;
}

void CloudEntryViewModel::Icon(Media::ImageSource const& icon)
{
    if (m_icon != icon)
    {
        m_icon = icon;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"Icon"});
    }
}

bool CloudEntryViewModel::IsCurrent() const noexcept
{
    return m_isCurrent;
}

void CloudEntryViewModel::IsCurrent(bool value)
{
    Change(m_isCurrent, value, L"IsCurrent");
}

Thickness CloudEntryViewModel::Indent() const
{
    return m_entry.isIndented ? slipway::ThemeResource<Thickness>(L"SidebarIndent") : Thickness{};
}

bool CloudEntryViewModel::CanExpand() const noexcept
{
    return m_entry.kind == skerry::CloudEntryKind::Service;
}

bool CloudEntryViewModel::IsExpanded() const noexcept
{
    return m_isExpanded;
}

void CloudEntryViewModel::IsExpanded(bool value)
{
    Change(m_isExpanded, value, L"IsExpanded");
}

void CloudEntryViewModel::Change(bool& property, bool value, const wchar_t* name)
{
    if (property != value)
    {
        property = value;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{name});
    }
}

event_token CloudEntryViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void CloudEntryViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
