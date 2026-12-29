#include "pch.h"
#include "ViewModels/MarkRowViewModel.h"
#if __has_include("MarkRowViewModel.g.cpp")
#include "MarkRowViewModel.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

MarkRowViewModel::MarkRowViewModel(Values values) : m_values{std::move(values)} {}

bool MarkRowViewModel::IsMarkedNow() const noexcept
{
    return m_values.isMarked;
}

void MarkRowViewModel::Mark(bool isMarked)
{
    m_values.isMarked = isMarked;
    m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"IsMarked"});
}

bool MarkRowViewModel::IsHeading() const noexcept
{
    return m_values.isHeading;
}

bool MarkRowViewModel::IsEntry() const noexcept
{
    return !m_values.isHeading;
}

Media::ImageSource MarkRowViewModel::Icon() const
{
    return m_values.icon;
}

Windows::Foundation::IReference<bool> MarkRowViewModel::IsMarked() const
{
    return m_values.isMarked;
}

hstring MarkRowViewModel::Name() const
{
    return hstring{m_values.name};
}

hstring MarkRowViewModel::Detail() const
{
    return hstring{m_values.detail};
}

bool MarkRowViewModel::HasDetail() const noexcept
{
    return !m_values.detail.empty();
}

hstring MarkRowViewModel::FirstValue() const
{
    return hstring{m_values.firstValue};
}

hstring MarkRowViewModel::SecondValue() const
{
    return hstring{m_values.secondValue};
}

event_token MarkRowViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void MarkRowViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
