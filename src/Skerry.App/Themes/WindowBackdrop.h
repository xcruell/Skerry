#pragma once

#include <winrt/Windows.System.h>

#include "Themes/GlassMaterial.h"

namespace skerry
{

// What is visible where the content of a window does not cover it: nothing, which WindowFrame needs for
// rounded corners, or the desktop behind it through glass.
struct WindowBackdrop : winrt::Microsoft::UI::Xaml::Media::SystemBackdropT<WindowBackdrop>
{
    using Target = winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop;

    WindowBackdrop();

    // Empty: completely transparent.
    void Show(const std::optional<GlassMaterial>& glass);

    void OnTargetConnected(Target const& target, winrt::Microsoft::UI::Xaml::XamlRoot const& xamlRoot);
    void OnTargetDisconnected(Target const& target);

private:
    void Fill(Target const& target) const;

    // The compositor of Windows itself needs this queue on its thread. XAML only creates its own.
    winrt::Windows::System::DispatcherQueueController m_queueController{nullptr};
    std::optional<GlassMaterial> m_glass;
    std::vector<Target> m_targets;
};

} // namespace skerry
