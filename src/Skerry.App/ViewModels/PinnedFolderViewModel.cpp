#include "pch.h"
#include "ViewModels/PinnedFolderViewModel.h"
#if __has_include("PinnedFolderViewModel.g.cpp")
#include "PinnedFolderViewModel.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

PinnedFolderViewModel::PinnedFolderViewModel(skerry::PinnedFolder folder, Media::ImageSource icon)
    : m_folder{std::move(folder)}, m_icon{std::move(icon)}
{
}

const skerry::PinnedFolder& PinnedFolderViewModel::Folder() const noexcept
{
    return m_folder;
}

hstring PinnedFolderViewModel::Name() const
{
    return hstring{m_folder.name};
}

void PinnedFolderViewModel::Name(std::wstring name)
{
    if (m_folder.name != name)
    {
        m_folder.name = std::move(name);
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"Name"});
    }
}

hstring PinnedFolderViewModel::Path() const
{
    return hstring{m_folder.path};
}

Media::ImageSource PinnedFolderViewModel::Icon() const
{
    return m_icon;
}

void PinnedFolderViewModel::Icon(Media::ImageSource const& icon)
{
    if (m_icon != icon)
    {
        m_icon = icon;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"Icon"});
    }
}

bool PinnedFolderViewModel::IsCurrent() const noexcept
{
    return m_isCurrent;
}

void PinnedFolderViewModel::IsCurrent(bool value)
{
    if (m_isCurrent != value)
    {
        m_isCurrent = value;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"IsCurrent"});
    }
}

event_token PinnedFolderViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void PinnedFolderViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
