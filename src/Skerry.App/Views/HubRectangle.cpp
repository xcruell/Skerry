#include "pch.h"
#include "Views/HubRectangle.h"

#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using Input::PointerRoutedEventArgs;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;
using winrt::Windows::System::VirtualKeyModifiers;

namespace
{

constexpr const wchar_t* ErrorContext = L"Select tiles";

// While the mouse button is down.
struct Drawing
{
    Point start{};
    bool keepsSelection{};
    bool hasMoved{};
};

void ShowFrame(FrameworkElement const& frame, Point start, Point end)
{
    Controls::Canvas::SetLeft(frame, std::min(start.X, end.X));
    Controls::Canvas::SetTop(frame, std::min(start.Y, end.Y));
    frame.Width(std::abs(end.X - start.X));
    frame.Height(std::abs(end.Y - start.Y));
    frame.Visibility(Visibility::Visible);
}

} // namespace

void EnableHubRectangle(UIElement const& area, UIElement const& scroller, UIElement const& tiles,
                        FrameworkElement const& frame, slipway::ErrorReporter& errors, HubRectangleHost host)
{
    const auto drawing = std::make_shared<std::optional<Drawing>>();
    const auto shared = std::make_shared<const HubRectangleHost>(std::move(host));

    // Tiles, buttons and scroll bars handle this event themselves, so it only arrives from the space beside
    // them.
    area.PointerPressed([&errors, drawing, shared, weakScroller = winrt::make_weak(scroller),
                         weakTiles = winrt::make_weak(tiles)](IInspectable const& sender,
                                                              PointerRoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            const auto visible = weakScroller.get();
            const auto content = weakTiles.get();
            if (!visible || !content || !shared->isWanted())
            {
                return;
            }
            const auto point = args.GetCurrentPoint(visible);
            // Fingers scroll instead.
            if (point.PointerDeviceType() != winrt::Microsoft::UI::Input::PointerDeviceType::Mouse ||
                !point.Properties().IsLeftButtonPressed() || point.Position().Y < 0)
            {
                return;
            }
            const bool isControlDown =
                (args.KeyModifiers() & VirtualKeyModifiers::Control) != VirtualKeyModifiers::None;
            *drawing = {args.GetCurrentPoint(content).Position(), isControlDown};
            shared->begin(isControlDown);
            sender.as<UIElement>().CapturePointer(args.Pointer());
            args.Handled(true);
        });
    });
    area.PointerMoved(
        [&errors, drawing, shared, weakTiles = winrt::make_weak(tiles),
         weakFrame = winrt::make_weak(frame)](IInspectable const&, PointerRoutedEventArgs const& args) {
            errors.Guard(ErrorContext, [&] {
                const auto content = weakTiles.get();
                const auto rectangle = weakFrame.get();
                if (!content || !rectangle || !*drawing)
                {
                    return;
                }
                const Point start = (*drawing)->start;
                const Point end = args.GetCurrentPoint(content).Position();
                const double distance = std::hypot(end.X - start.X, end.Y - start.Y);
                if ((*drawing)->hasMoved || distance >= slipway::ThemeResource<double>(L"DragThreshold"))
                {
                    (*drawing)->hasMoved = true;
                    ShowFrame(rectangle, start, end);
                    shared->select({start.X, start.Y, end.X, end.Y});
                }
            });
        });
    area.PointerReleased([drawing](IInspectable const& sender, PointerRoutedEventArgs const& args) {
        if (*drawing)
        {
            sender.as<UIElement>().ReleasePointerCapture(args.Pointer());
        }
    });
    // Also raised after releasing the button, and if another window takes the mouse away.
    area.PointerCaptureLost(
        [&errors, drawing, weakFrame = winrt::make_weak(frame)](IInspectable const&, auto&&) {
            errors.Guard(ErrorContext, [&] {
                drawing->reset();
                if (const auto rectangle = weakFrame.get())
                {
                    rectangle.Visibility(Visibility::Collapsed);
                }
            });
        });
}

} // namespace skerry
