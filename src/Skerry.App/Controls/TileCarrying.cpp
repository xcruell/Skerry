#include "pch.h"
#include "Controls/TileCarrying.h"

#include "Slipway/Controls/DragPicture.h"
#include "Slipway/Controls/RepeaterElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;

namespace
{

constexpr const wchar_t* ErrorContext = L"Drag to hub";

// The state of one repeater, shared by its event handlers.
class Carry
{
public:
    Carry(TileCarrying actions, slipway::ErrorReporter& errors)
        : m_actions{std::move(actions)}, m_errors{errors}
    {
    }

    void Press(ItemsRepeater const& tiles, Point position, IInspectable const& source)
    {
        Cancel();
        m_source = source.try_as<DependencyObject>();
        m_tile = slipway::FindElementOf(tiles, source).try_as<FrameworkElement>();
        m_start = position;
    }

    // Returns whether a tile is being carried.
    bool Move(ItemsRepeater const& tiles, Point position, Input::Pointer const& pointer)
    {
        if (!m_picture && !Begin(tiles, position, pointer))
        {
            return false;
        }
        m_actions.moved(position);
        return true;
    }

    void Drop(Point position)
    {
        const auto tile = m_picture ? m_tile.get() : nullptr;
        Cancel();
        if (tile)
        {
            m_actions.dropped(tile, position);
        }
    }

    void Cancel()
    {
        m_tile = nullptr;
        if (m_picture)
        {
            m_picture.reset();
            m_actions.moved(std::nullopt);
        }
    }

    [[nodiscard]] bool IsCarrying() const noexcept
    {
        return m_picture.has_value();
    }

private:
    bool Begin(ItemsRepeater const& tiles, Point position, Input::Pointer const& pointer)
    {
        const auto tile = m_tile.get();
        const float distance = std::hypot(position.X - m_start.X, position.Y - m_start.Y);
        if (!tile || distance < static_cast<float>(slipway::ThemeResource<double>(L"DragThreshold")) ||
            !m_actions.isWanted())
        {
            return false;
        }
        slipway::TakePointer(tiles, m_source.get(), pointer);
        m_picture.emplace(tile, position, m_errors);
        return true;
    }

    TileCarrying m_actions;
    slipway::ErrorReporter& m_errors;
    // The element under the pressed mouse button, and its tile.
    winrt::weak_ref<DependencyObject> m_source;
    winrt::weak_ref<FrameworkElement> m_tile;
    Point m_start{};
    std::optional<slipway::DragPicture> m_picture;
};

} // namespace

void EnableTileCarrying(ItemsRepeater const& tiles, slipway::ErrorReporter& errors, TileCarrying actions)
{
    const auto carry = std::make_shared<Carry>(std::move(actions), errors);
    const auto onPointer = [&errors, carry](auto action) {
        return winrt::box_value(Input::PointerEventHandler{
            [&errors, carry, action](IInspectable const& sender, Input::PointerRoutedEventArgs const& args) {
                errors.Guard(ErrorContext, [&] {
                    const auto view = sender.as<ItemsRepeater>();
                    action(*carry, view, args, args.GetCurrentPoint(view.XamlRoot().Content()));
                });
            }});
    };
    // Buttons mark these events as handled, but they are needed here as well.
    constexpr bool HandledToo = true;
    tiles.AddHandler(
        UIElement::PointerPressedEvent(),
        onPointer([](Carry& state, ItemsRepeater const& view, auto const& args, auto const& point) {
            if (point.Properties().IsLeftButtonPressed())
            {
                state.Press(view, point.Position(), args.OriginalSource());
            }
        }),
        HandledToo);
    tiles.AddHandler(
        UIElement::PointerMovedEvent(),
        onPointer([](Carry& state, ItemsRepeater const& view, auto const& args, auto const& point) {
            if (state.Move(view, point.Position(), args.Pointer()))
            {
                args.Handled(true);
            }
        }),
        HandledToo);
    tiles.AddHandler(
        UIElement::PointerReleasedEvent(),
        onPointer([](Carry& state, ItemsRepeater const& view, auto const& args, auto const& point) {
            const bool wasCarrying = state.IsCarrying();
            state.Drop(point.Position());
            if (wasCarrying)
            {
                view.ReleasePointerCapture(args.Pointer());
            }
        }),
        HandledToo);
    // Also raised for the button when the drag begins. Only the loss of the own capture ends it.
    tiles.AddHandler(UIElement::PointerCaptureLostEvent(),
                     onPointer([](Carry& state, ItemsRepeater const& view, auto const& args, auto const&) {
                         if (args.OriginalSource() == view)
                         {
                             state.Cancel();
                         }
                     }),
                     HandledToo);
    tiles.PreviewKeyDown([&errors, carry](auto&&, Input::KeyRoutedEventArgs const& args) {
        if (args.Key() == winrt::Windows::System::VirtualKey::Escape && carry->IsCarrying())
        {
            args.Handled(true);
            errors.Guard(ErrorContext, [&] { carry->Cancel(); });
        }
    });
}

} // namespace skerry
