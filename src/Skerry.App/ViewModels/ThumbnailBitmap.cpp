#include "pch.h"
#include "ViewModels/ThumbnailBitmap.h"

namespace skerry
{

winrt::Microsoft::UI::Xaml::Media::ImageSource CreateBitmap(const Thumbnail& thumbnail)
{
    const winrt::Microsoft::UI::Xaml::Media::Imaging::WriteableBitmap bitmap{thumbnail.size.width,
                                                                             thumbnail.size.height};
    const auto buffer = bitmap.PixelBuffer();
    THROW_HR_IF(E_BOUNDS, buffer.Capacity() < thumbnail.pixels.size());
    std::ranges::copy(thumbnail.pixels, buffer.data());
    bitmap.Invalidate();
    return bitmap;
}

} // namespace skerry
