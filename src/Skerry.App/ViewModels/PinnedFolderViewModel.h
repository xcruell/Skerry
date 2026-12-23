#pragma once

#include "PinnedFolderViewModel.g.h"

#include "Shell/QuickAccessService.h"

namespace winrt::Skerry::implementation
{

struct PinnedFolderViewModel : PinnedFolderViewModelT<PinnedFolderViewModel>
{
    PinnedFolderViewModel(skerry::PinnedFolder folder, Microsoft::UI::Xaml::Media::ImageSource icon);

    hstring Name() const;
    hstring Path() const;
    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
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
