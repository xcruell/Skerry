#pragma once

#include "FileItemViewModel.g.h"

#include "Domain/FileItem.h"
#include "Shell/ThumbnailLoader.h"

namespace winrt::Skerry::implementation
{

struct FileItemViewModel : FileItemViewModelT<FileItemViewModel>
{
    explicit FileItemViewModel(skerry::FileItem item);
    ~FileItemViewModel();

    [[nodiscard]] const skerry::FileItem& Item() const noexcept;

    hstring Name() const;
    hstring Details() const;
    Microsoft::UI::Xaml::Media::ImageSource Thumbnail() const;
    double ThumbnailWidth() const noexcept;
    double ThumbnailHeight() const noexcept;

    // Starts a new loading process and abandons the previous one.
    [[nodiscard]] std::stop_token BeginThumbnail();
    void ShowThumbnail(const skerry::Thumbnail& thumbnail, double scale);
    void ShowThumbnailFailure();
    // Frees the image and abandons loading.
    void ClearThumbnail();

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    void RaiseThumbnailChanged();

    skerry::FileItem m_item;
    std::optional<skerry::PixelSize> m_imageSize;
    bool m_hasThumbnailFailed{};
    Microsoft::UI::Xaml::Media::Imaging::WriteableBitmap m_thumbnail{nullptr};
    double m_thumbnailWidth{};
    double m_thumbnailHeight{};
    std::stop_source m_loading;
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
