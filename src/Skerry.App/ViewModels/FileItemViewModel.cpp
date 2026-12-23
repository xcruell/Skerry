#include "pch.h"
#include "ViewModels/FileItemViewModel.h"
#if __has_include("FileItemViewModel.g.cpp")
#include "FileItemViewModel.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

FileItemViewModel::FileItemViewModel(skerry::FileItem item) : m_item{std::move(item)} {}

FileItemViewModel::~FileItemViewModel()
{
    m_loading.request_stop();
}

const skerry::FileItem& FileItemViewModel::Item() const noexcept
{
    return m_item;
}

hstring FileItemViewModel::Name() const
{
    return hstring{m_item.name};
}

hstring FileItemViewModel::Details() const
{
    const std::wstring description = skerry::DescribeItem(m_item, m_imageSize);
    return hstring{m_hasThumbnailFailed ? description + L" · keine Vorschau" : description};
}

Media::ImageSource FileItemViewModel::Thumbnail() const
{
    return m_thumbnail;
}

double FileItemViewModel::ThumbnailWidth() const noexcept
{
    return m_thumbnailWidth;
}

double FileItemViewModel::ThumbnailHeight() const noexcept
{
    return m_thumbnailHeight;
}

std::stop_token FileItemViewModel::BeginThumbnail()
{
    m_loading.request_stop();
    m_loading = {};
    return m_loading.get_token();
}

void FileItemViewModel::ShowThumbnail(const skerry::Thumbnail& thumbnail, double scale)
{
    m_thumbnail = Media::Imaging::WriteableBitmap{thumbnail.size.width, thumbnail.size.height};
    const auto buffer = m_thumbnail.PixelBuffer();
    THROW_HR_IF(E_BOUNDS, buffer.Capacity() < thumbnail.pixels.size());
    std::ranges::copy(thumbnail.pixels, buffer.data());
    m_thumbnail.Invalidate();

    m_thumbnailWidth = thumbnail.size.width / scale;
    m_thumbnailHeight = thumbnail.size.height / scale;
    m_imageSize = thumbnail.originalSize;
    m_hasThumbnailFailed = false;
    RaiseThumbnailChanged();
}

void FileItemViewModel::ShowThumbnailFailure()
{
    m_hasThumbnailFailed = true;
    RaiseThumbnailChanged();
}

void FileItemViewModel::ClearThumbnail()
{
    m_loading.request_stop();
    if (m_thumbnail)
    {
        m_thumbnail = nullptr;
        RaiseThumbnailChanged();
    }
}

void FileItemViewModel::RaiseThumbnailChanged()
{
    for (const wchar_t* property : {L"ThumbnailWidth", L"ThumbnailHeight", L"Thumbnail", L"Details"})
    {
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{property});
    }
}

event_token FileItemViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void FileItemViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
