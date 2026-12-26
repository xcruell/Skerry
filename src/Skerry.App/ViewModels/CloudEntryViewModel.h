#pragma once

#include "CloudEntryViewModel.g.h"

#include "Domain/PinnedFolder.h"

namespace skerry
{

enum class CloudEntryKind
{
    // Can be expanded.
    Service,
    Folder,
    File,
};

struct CloudEntry
{
    PinnedFolder place;
    CloudEntryKind kind{CloudEntryKind::Folder};
    // Whether it lies below its service instead of directly in the section.
    bool isIndented{};

    [[nodiscard]] bool operator==(const CloudEntry&) const = default;
};

} // namespace skerry

namespace winrt::Skerry::implementation
{

struct CloudEntryViewModel : CloudEntryViewModelT<CloudEntryViewModel>
{
    // icon may be null until it is loaded.
    CloudEntryViewModel(skerry::CloudEntry entry, Microsoft::UI::Xaml::Media::ImageSource icon);

    const skerry::CloudEntry& Entry() const noexcept;

    hstring Name() const;
    hstring Path() const;
    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
    void Icon(Microsoft::UI::Xaml::Media::ImageSource const& icon);
    bool IsCurrent() const noexcept;
    void IsCurrent(bool value);
    Microsoft::UI::Xaml::Thickness Indent() const;
    bool CanExpand() const noexcept;
    bool IsExpanded() const noexcept;
    void IsExpanded(bool value);

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    void Change(bool& property, bool value, const wchar_t* name);

    skerry::CloudEntry m_entry;
    Microsoft::UI::Xaml::Media::ImageSource m_icon;
    bool m_isCurrent{};
    bool m_isExpanded{};
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
