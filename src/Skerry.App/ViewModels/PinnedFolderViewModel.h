#pragma once

#include "PinnedFolderViewModel.g.h"

#include "Domain/PinnedFolder.h"

namespace winrt::Skerry::implementation
{

struct PinnedFolderViewModel : PinnedFolderViewModelT<PinnedFolderViewModel>
{
    PinnedFolderViewModel(skerry::PinnedFolder folder, Microsoft::UI::Xaml::Media::ImageSource icon);

    const skerry::PinnedFolder& Folder() const noexcept;

    hstring Name() const;
    void Name(std::wstring name);
    hstring Path() const;
    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
    void Icon(Microsoft::UI::Xaml::Media::ImageSource const& icon);
    bool IsCurrent() const noexcept;
    void IsCurrent(bool value);

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    skerry::PinnedFolder m_folder;
    Microsoft::UI::Xaml::Media::ImageSource m_icon;
    bool m_isCurrent{};
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
