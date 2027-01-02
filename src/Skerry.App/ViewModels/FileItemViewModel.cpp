#include "pch.h"
#include "ViewModels/FileItemViewModel.h"
#if __has_include("FileItemViewModel.g.cpp")
#include "FileItemViewModel.g.cpp"
#endif

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Slipway/Themes/PictureBitmap.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

FileItemViewModel::FileItemViewModel(slipway::FileItem item) : m_item{std::move(item)} {}

FileItemViewModel::~FileItemViewModel()
{
    m_loading.request_stop();
}

const slipway::FileItem& FileItemViewModel::Item() const noexcept
{
    return m_item;
}

hstring FileItemViewModel::Name() const
{
    return hstring{m_item.name};
}

bool FileItemViewModel::IsFolder() const noexcept
{
    return m_item.isFolder;
}

hstring FileItemViewModel::RelativePath() const
{
    return hstring{m_item.RelativePath()};
}

hstring FileItemViewModel::LocationSuffix() const
{
    return m_item.location.empty() ? hstring{} : hstring{L"   " + m_item.location};
}

hstring FileItemViewModel::Details() const
{
    std::wstring description = skerry::DescribeItem(m_item, m_imageSize);
    if (!m_item.location.empty())
    {
        description = std::format(L"{} · {}", m_item.location, description);
    }
    return hstring{m_hasThumbnailFailed
                       ? std::format(L"{} · {}", description, skerry::CurrentTexts().noPreview())
                       : description};
}

hstring FileItemViewModel::Modified() const
{
    return hstring{slipway::FormatTime(m_item.modified)};
}

hstring FileItemViewModel::Type() const
{
    return hstring{skerry::DescribeType(m_item)};
}

hstring FileItemViewModel::Size() const
{
    return m_item.isFolder ? hstring{} : hstring{slipway::FormatSize(m_item.size)};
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

bool FileItemViewModel::HasPreviewPlate() const noexcept
{
    return m_hasPreviewPlate;
}

bool FileItemViewModel::HasShortcutArrow() const noexcept
{
    return m_hasShortcutArrow;
}

double FileItemViewModel::ImageOpacity() const
{
    return m_isCut           ? slipway::ThemeResource<double>(L"CutOpacity")
           : m_item.isHidden ? slipway::ThemeResource<double>(L"HiddenOpacity")
                             : 1.0;
}

void FileItemViewModel::Update(slipway::FileItem item)
{
    m_item = std::move(item);
    for (const wchar_t* property : {L"Details", L"Modified", L"Type", L"Size", L"ImageOpacity"})
    {
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{property});
    }
}

void FileItemViewModel::IsCut(bool isCut)
{
    if (isCut != m_isCut)
    {
        m_isCut = isCut;
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{L"ImageOpacity"});
    }
}

std::stop_token FileItemViewModel::BeginThumbnail()
{
    m_loading.request_stop();
    m_loading = {};
    return m_loading.get_token();
}

void FileItemViewModel::ShowIcon(Media::ImageSource const& icon, double size, bool hasShortcutArrow)
{
    m_hasShortcutArrow = hasShortcutArrow;
    m_thumbnail = icon;
    m_thumbnailWidth = size;
    m_thumbnailHeight = size;
    RaiseThumbnailChanged();
}

void FileItemViewModel::ShowThumbnail(const skerry::Thumbnail& thumbnail, double scale)
{
    // After a change of the size, the previous picture is still there and better.
    if (thumbnail.isPlaceholder && m_thumbnail)
    {
        return;
    }
    m_thumbnail = slipway::CreateBitmap(thumbnail);
    m_thumbnailWidth = thumbnail.size.width / scale;
    m_thumbnailHeight = thumbnail.size.height / scale;
    m_imageSize = thumbnail.originalSize;
    // Icons from the shell are transparent as well, but made to be visible everywhere.
    m_hasPreviewPlate = thumbnail.isTransparent && thumbnail.originalSize;
    m_hasShortcutArrow = false;
    m_hasThumbnailFailed = false;
    RaiseThumbnailChanged();
}

void FileItemViewModel::ShowThumbnailFailure()
{
    m_hasThumbnailFailed = true;
    RaiseThumbnailChanged();
}

void FileItemViewModel::StretchThumbnail(double factor)
{
    m_thumbnailWidth *= factor;
    m_thumbnailHeight *= factor;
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
    for (const wchar_t* property : {L"ThumbnailWidth", L"ThumbnailHeight", L"HasPreviewPlate",
                                    L"HasShortcutArrow", L"Thumbnail", L"Details"})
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
