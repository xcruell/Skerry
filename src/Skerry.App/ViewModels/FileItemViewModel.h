#pragma once

#include "FileItemViewModel.g.h"

#include "Slipway.Core/Domain/FileItem.h"
#include "Shell/ThumbnailLoader.h"

namespace winrt::Skerry::implementation
{

struct FileItemViewModel : FileItemViewModelT<FileItemViewModel>
{
    explicit FileItemViewModel(slipway::FileItem item);
    ~FileItemViewModel();

    [[nodiscard]] const slipway::FileItem& Item() const noexcept;

    hstring Name() const;
    bool IsFolder() const noexcept;
    hstring RelativePath() const;
    hstring LocationSuffix() const;
    hstring Details() const;
    hstring Modified() const;
    hstring Type() const;
    hstring Size() const;
    Microsoft::UI::Xaml::Media::ImageSource Thumbnail() const;
    double ThumbnailWidth() const noexcept;
    double ThumbnailHeight() const noexcept;
    bool HasPreviewPlate() const noexcept;
    bool HasShortcutArrow() const noexcept;
    double ImageOpacity() const;

    // The same entry after it was changed. The name stays.
    void Update(slipway::FileItem item);
    // The entry lies on the clipboard and will be moved.
    void IsCut(bool isCut);

    // Starts a new loading process and abandons the previous one.
    [[nodiscard]] std::stop_token BeginThumbnail();
    // size is in device-independent pixels.
    void ShowIcon(Microsoft::UI::Xaml::Media::ImageSource const& icon, double size,
                  bool hasShortcutArrow = false);
    void ShowThumbnail(const skerry::Thumbnail& thumbnail, double scale);
    void ShowThumbnailFailure();
    // Changes the size of the current image without loading it again.
    void StretchThumbnail(double factor);
    // Frees the image and abandons loading.
    void ClearThumbnail();

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    void RaiseThumbnailChanged();

    slipway::FileItem m_item;
    std::optional<slipway::PixelSize> m_imageSize;
    bool m_hasThumbnailFailed{};
    Microsoft::UI::Xaml::Media::ImageSource m_thumbnail{nullptr};
    double m_thumbnailWidth{};
    double m_thumbnailHeight{};
    bool m_hasPreviewPlate{};
    bool m_hasShortcutArrow{};
    bool m_isCut{};
    std::stop_source m_loading;
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
