#include "pch.h"
#include "ViewModels/RenameRowViewModel.h"
#if __has_include("RenameRowViewModel.g.cpp")
#include "RenameRowViewModel.g.cpp"
#endif

#include "Slipway.Core/Domain/FileTime.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

RenameRowViewModel::RenameRowViewModel(const skerry::BulkRenaming::Entry& entry, Media::ImageSource icon,
                                       bool showsModified)
    : m_icon{std::move(icon)}, m_oldName{entry.item.name}, m_modified{entry.item.modified},
      m_showsModified{showsModified}, m_newName{entry.newName}, m_problem{entry.problem},
      m_isChosen{entry.isChosen}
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
    // Always, because a click changes the mark by itself.
    m_isChosen = entry.isChosen;
    m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"IsChosen"});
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

Windows::Foundation::IReference<bool> RenameRowViewModel::IsChosen() const
{
    return m_isChosen;
}

hstring RenameRowViewModel::OldName() const
{
    return hstring{m_oldName};
}

hstring RenameRowViewModel::Modified() const
{
    return hstring{slipway::FormatTime(m_modified, slipway::TimePrecision::Seconds)};
}

bool RenameRowViewModel::ShowsModified() const noexcept
{
    return m_showsModified;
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
