#include "pch.h"
#include "Themes/GlassBrush.h"
#if __has_include("GlassBrush.g.cpp")
#include "GlassBrush.g.cpp"
#endif

#include <winrt/Microsoft.UI.Composition.h>

#include "Themes/GlassEffect.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Composition;

void GlassBrush::Show(const skerry::GlassMaterial& glass)
{
    if (glass == m_glass)
    {
        return;
    }
    m_glass = glass;
    if (m_isConnected)
    {
        CreateBrush();
    }
}

void GlassBrush::OnConnected()
{
    m_isConnected = true;
    CreateBrush();
}

void GlassBrush::OnDisconnected()
{
    m_isConnected = false;
    CompositionBrush(nullptr);
}

void GlassBrush::CreateBrush()
{
    const auto compositor = Microsoft::UI::Xaml::Media::CompositionTarget::GetCompositorForCurrentThread();
    const skerry::ColorValue tint = m_glass.tint;
    if (tint.alpha == 255)
    {
        CompositionBrush(compositor.CreateColorBrush({255, tint.red, tint.green, tint.blue}));
        return;
    }
    constexpr const wchar_t* Source = L"Backdrop";
    const auto brush =
        compositor
            .CreateEffectFactory(skerry::CreateGlassEffect(m_glass, CompositionEffectSourceParameter{Source}))
            .CreateBrush();
    brush.SetSourceParameter(Source, compositor.CreateBackdropBrush());
    CompositionBrush(brush);
}

} // namespace winrt::Skerry::implementation
