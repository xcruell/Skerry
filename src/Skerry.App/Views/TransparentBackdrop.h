#pragma once

#include <winrt/Windows.System.h>

namespace skerry
{

// Makes everything transparent that the content of a window does not cover, instead of white or black.
// WindowFrame needs this for rounded corners.
struct TransparentBackdrop : winrt::Microsoft::UI::Xaml::Media::SystemBackdropT<TransparentBackdrop>
{
    TransparentBackdrop();

    void OnTargetConnected(winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop const& target,
                           winrt::Microsoft::UI::Xaml::XamlRoot const& xamlRoot);
    void OnTargetDisconnected(winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop const& target);

private:
    // The compositor of Windows itself needs this queue on its thread. XAML only creates its own.
    winrt::Windows::System::DispatcherQueueController m_queueController{nullptr};
};

} // namespace skerry
