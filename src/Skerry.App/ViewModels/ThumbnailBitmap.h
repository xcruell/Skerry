#pragma once

#include "Shell/ThumbnailLoader.h"

namespace skerry
{

// The pixels in the form that XAML can show. Call it only on the UI thread.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Media::ImageSource CreateBitmap(const Thumbnail& thumbnail);

} // namespace skerry
