#include "pch.h"
#include "Themes/WindowBackdrop.h"

#include <DispatcherQueue.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Microsoft.UI.Composition.h>

#include "Themes/GlassEffect.h"

namespace skerry
{

using namespace winrt::Windows::UI::Composition;

WindowBackdrop::WindowBackdrop()
{
    if (!winrt::Windows::System::DispatcherQueue::GetForCurrentThread())
    {
        const DispatcherQueueOptions options{sizeof(options), DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE};
        THROW_IF_FAILED(CreateDispatcherQueueController(
            options, reinterpret_cast<ABI::Windows::System::IDispatcherQueueController**>(
                         winrt::put_abi(m_queueController))));
    }
}

void WindowBackdrop::Show(const std::optional<GlassMaterial>& glass)
{
    m_glass = glass;
    for (const Target& target : m_targets)
    {
        Fill(target);
    }
}

void WindowBackdrop::OnTargetConnected(Target const& target, winrt::Microsoft::UI::Xaml::XamlRoot const&)
{
    m_targets.push_back(target);
    Fill(target);
}

void WindowBackdrop::OnTargetDisconnected(Target const& target)
{
    std::erase(m_targets, target);
    target.SystemBackdrop(nullptr);
}

void WindowBackdrop::Fill(Target const& target) const
{
    const Compositor compositor;
    if (!m_glass)
    {
        target.SystemBackdrop(compositor.CreateColorBrush(winrt::Windows::UI::Color{0, 0, 0, 0}));
        return;
    }
    constexpr const wchar_t* Source = L"Desktop";
    const auto brush =
        compositor.CreateEffectFactory(CreateGlassEffect(*m_glass, CompositionEffectSourceParameter{Source}))
            .CreateBrush();
    brush.SetSourceParameter(Source, compositor.CreateHostBackdropBrush());
    target.SystemBackdrop(brush);
}

} // namespace skerry
