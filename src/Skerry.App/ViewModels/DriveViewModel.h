#pragma once

#include "DriveViewModel.g.h"

#include "Slipway.Core/FileSystem/DriveReader.h"

namespace winrt::Skerry::implementation
{

struct DriveViewModel : DriveViewModelT<DriveViewModel>
{
    DriveViewModel(slipway::Drive drive, Microsoft::UI::Xaml::Media::ImageSource icon);

    [[nodiscard]] const slipway::Drive& Drive() const noexcept;
    void ShowSpace(const slipway::Result<slipway::DriveSpace>& space);

    hstring Name() const;
    // Begins with the letter, so that it stays visible in a small tile.
    [[nodiscard]] std::wstring ShortName() const;
    hstring Path() const;
    hstring Status() const;
    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
    bool HasSpace() const noexcept;
    double UsedPercent() const noexcept;
    bool IsAlmostFull() const noexcept;

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    // The name that the user gave the drive, or what kind of drive it is.
    [[nodiscard]] std::wstring Label() const;

    slipway::Drive m_drive;
    Microsoft::UI::Xaml::Media::ImageSource m_icon;
    std::wstring m_label;
    std::wstring m_status;
    std::optional<double> m_usedPercent;
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
