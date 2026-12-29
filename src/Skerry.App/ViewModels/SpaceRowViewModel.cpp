#include "pch.h"
#include "ViewModels/SpaceRowViewModel.h"
#if __has_include("SpaceRowViewModel.g.cpp")
#include "SpaceRowViewModel.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

SpaceRowViewModel::SpaceRowViewModel(Values values) : m_values{std::move(values)} {}

const SpaceRowViewModel::Values& SpaceRowViewModel::Shown() const noexcept
{
    return m_values;
}

void SpaceRowViewModel::Update(Values values)
{
    const Values old = std::exchange(m_values, std::move(values));
    const auto tell = [this](bool hasChanged, const wchar_t* property) {
        if (hasChanged)
        {
            m_propertyChanged(*this, Data::PropertyChangedEventArgs{property});
        }
    };
    tell(old.icon != m_values.icon, L"Icon");
    tell(old.name != m_values.name, L"Name");
    tell(old.detail != m_values.detail, L"Detail");
    tell(old.size != m_values.size, L"Size");
    tell(old.share != m_values.share, L"Share");
    tell(old.indent != m_values.indent, L"Indent");
    tell(old.canOpen != m_values.canOpen || old.isOpen != m_values.isOpen, L"IsClosed");
    tell(old.canOpen != m_values.canOpen || old.isOpen != m_values.isOpen, L"IsOpen");
}

Media::ImageSource SpaceRowViewModel::Icon() const
{
    return m_values.icon;
}

hstring SpaceRowViewModel::Name() const
{
    return hstring{m_values.name};
}

hstring SpaceRowViewModel::Detail() const
{
    return hstring{m_values.detail};
}

hstring SpaceRowViewModel::Size() const
{
    return hstring{m_values.size};
}

double SpaceRowViewModel::Share() const noexcept
{
    return m_values.share;
}

Thickness SpaceRowViewModel::Indent() const noexcept
{
    return m_values.indent;
}

bool SpaceRowViewModel::IsClosed() const noexcept
{
    return m_values.canOpen && !m_values.isOpen;
}

bool SpaceRowViewModel::IsOpen() const noexcept
{
    return m_values.canOpen && m_values.isOpen;
}

event_token SpaceRowViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void SpaceRowViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
