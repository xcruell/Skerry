#pragma once

#include "RenameRowViewModel.g.h"

#include "ViewModels/BulkRenaming.h"

namespace winrt::Skerry::implementation
{

struct RenameRowViewModel : RenameRowViewModelT<RenameRowViewModel>
{
    RenameRowViewModel(const skerry::BulkRenaming::Entry& entry, Microsoft::UI::Xaml::Media::ImageSource icon,
                       bool showsModified);

    // The new name of the same entry.
    void Update(const skerry::BulkRenaming::Entry& entry);

    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
    Windows::Foundation::IReference<bool> IsChosen() const;
    hstring OldName() const;
    hstring Modified() const;
    bool ShowsModified() const noexcept;
    hstring ChangedName() const;
    hstring SameName() const;
    hstring Problem() const;
    bool HasProblem() const noexcept;

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    Microsoft::UI::Xaml::Media::ImageSource m_icon;
    std::wstring m_oldName;
    uint64_t m_modified;
    bool m_showsModified;
    std::wstring m_newName;
    std::optional<slipway::FileErrorKind> m_problem;
    Windows::Foundation::IReference<bool> m_isChosen;
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
