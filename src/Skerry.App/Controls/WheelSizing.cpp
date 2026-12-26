#include "pch.h"
#include "Controls/WheelSizing.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;

void EnableWheelSizing(UIElement const& area, ViewOptions& options, SizeKind kind,
                       slipway::ErrorReporter& errors)
{
    area.PointerWheelChanged([&options, kind, &errors](winrt::Windows::Foundation::IInspectable const& sender,
                                                       Input::PointerRoutedEventArgs const& args) {
        errors.Guard(L"Size", [&] {
            if (args.KeyModifiers() == winrt::Windows::System::VirtualKeyModifiers::Control)
            {
                args.Handled(true);
                const auto point = args.GetCurrentPoint(sender.as<UIElement>());
                point.Properties().MouseWheelDelta() > 0 ? options.Enlarge(kind) : options.Shrink(kind);
            }
        });
    });
}

} // namespace skerry
