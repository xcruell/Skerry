#include "pch.h"
#include "ViewModels/RenameRowViewModel.h"
#if __has_include("RenameRowViewModel.g.cpp")
#include "RenameRowViewModel.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

RenameRowViewModel::RenameRowViewModel(const skerry::BulkRenaming::Entry& entry, Media::ImageSource icon)
    : m_icon{std::move(icon)}, m_oldName{entry.item.name}, m_newName{entry.newName}, m_problem{entry.problem}
{
}

void RenameRowViewModel::Update(const skerry::BulkRenaming::Entry& entry)
{
    if (m_newName != entry.newName)
    {
        m_newName = entry.newName;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"ChangedName"});
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"SameName"});
    }
    if (m_problem != entry.problem)
    {
        m_problem = entry.problem;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"Problem"});
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"HasProblem"});
    }
}

Media::ImageSource RenameRowViewModel::Icon() const
{
    return m_icon;
}

hstring RenameRowViewModel::OldName() const
{
    return hstring{m_oldName};
}

hstring RenameRowViewModel::ChangedName() const
{
    return m_newName == m_oldName ? hstring{} : hstring{m_newName};
}

hstring RenameRowViewModel::SameName() const
{
    return m_newName == m_oldName ? hstring{m_newName} : hstring{};
}

hstring RenameRowViewModel::Problem() const
{
    return m_problem ? hstring{slipway::FileError{*m_problem, 0, {}}.Message()} : hstring{};
}

bool RenameRowViewModel::HasProblem() const noexcept
{
    return m_problem.has_value();
}

event_token RenameRowViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void RenameRowViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
