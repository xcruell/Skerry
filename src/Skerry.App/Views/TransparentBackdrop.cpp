#include "pch.h"
#include "Views/TransparentBackdrop.h"

#include <DispatcherQueue.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Microsoft.UI.Composition.h>

namespace skerry
{

TransparentBackdrop::TransparentBackdrop()
{
    if (!winrt::Windows::System::DispatcherQueue::GetForCurrentThread())
    {
        const DispatcherQueueOptions options{sizeof(options), DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE};
        THROW_IF_FAILED(CreateDispatcherQueueController(
            options, reinterpret_cast<ABI::Windows::System::IDispatcherQueueController**>(
                         winrt::put_abi(m_queueController))));
    }
}

void TransparentBackdrop::OnTargetConnected(
    winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop const& target,
    winrt::Microsoft::UI::Xaml::XamlRoot const&)
{
    const winrt::Windows::UI::Composition::Compositor compositor;
    target.SystemBackdrop(compositor.CreateColorBrush(winrt::Windows::UI::Color{0, 0, 0, 0}));
}

void TransparentBackdrop::OnTargetDisconnected(
    winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop const& target)
{
    target.SystemBackdrop(nullptr);
}

} // namespace skerry
