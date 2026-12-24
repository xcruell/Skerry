#include "pch.h"
#include "Controls/TileReordering.h"

#include "Controls/RepeaterElements.h"
#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;
using winrt::Windows::System::VirtualKey;

namespace
{

constexpr const wchar_t* ErrorContext = L"Reorder folders";
constexpr int32_t None = -1;

// The state of one repeater, shared by its event handlers.
class TileDrag
{
public:
    TileDrag(std::function<void(int32_t, int32_t)> move, std::function<void()> finished)
        : m_move{std::move(move)}, m_finished{std::move(finished)}
    {
    }

    void Press(ItemsRepeater const& tiles, Point position)
    {
        m_index = FindIndexAt(tiles, position);
        m_start = position;
        m_isDragging = false;
    }

    // Returns whether a tile is being dragged.
    bool Drag(ItemsRepeater const& tiles, Point position, Input::Pointer const& pointer)
    {
        if (m_index == None)
        {
            return false;
        }
        if (!m_isDragging)
        {
            const float distance = std::hypot(position.X - m_start.X, position.Y - m_start.Y);
            if (distance < static_cast<float>(ThemeResource<double>(L"DragThreshold")))
            {
                return false;
            }
            // Takes the mouse away from the button, which then no longer counts it as a click.
            tiles.TryGetElement(m_index).ReleasePointerCaptures();
            tiles.CapturePointer(pointer);
            m_isDragging = true;
            Highlight(tiles, true);
        }
        if (const int32_t target = FindIndexAt(tiles, position); target != None && target != m_index)
        {
            MoveTo(tiles, target);
            Highlight(tiles, true);
        }
        return true;
    }

    void End(ItemsRepeater const& tiles)
    {
        const bool wasDragging = std::exchange(m_isDragging, false);
        if (wasDragging)
        {
            Highlight(tiles, false);
            m_finished();
        }
        m_index = None;
    }

    [[nodiscard]] bool IsDragging() const noexcept
    {
        return m_isDragging;
    }

    void MoveByKey(ItemsRepeater const& tiles, UIElement const& tile, int32_t distance)
    {
        m_index = tiles.GetElementIndex(tile);
        const int32_t target = m_index + distance;
        if (m_index != None && target >= 0 && target < tiles.ItemsSourceView().Count())
        {
            MoveTo(tiles, target);
            tiles.TryGetElement(target).Focus(FocusState::Keyboard);
            m_finished();
        }
        m_index = None;
    }

private:
    void MoveTo(ItemsRepeater const& tiles, int32_t target)
    {
        // The repeater reuses the element for another tile.
        Highlight(tiles, false);
        m_move(m_index, target);
        m_index = target;
        tiles.UpdateLayout();
    }

    void Highlight(ItemsRepeater const& tiles, bool isDragged) const
    {
        if (const auto tile = tiles.TryGetElement(m_index))
        {
            tile.Opacity(isDragged ? ThemeResource<double>(L"DraggedOpacity") : 1.0);
        }
    }

    std::function<void(int32_t, int32_t)> m_move;
    std::function<void()> m_finished;
    // The tile under the pressed mouse button.
    int32_t m_index{None};
    Point m_start{};
    bool m_isDragging{};
};

} // namespace

void EnableTileReordering(ItemsRepeater const& tiles, ErrorReporter& errors,
                          std::function<void(int32_t, int32_t)> move, std::function<void()> finished)
{
    const auto drag = std::make_shared<TileDrag>(std::move(move), std::move(finished));
    const auto onPointer = [&errors, drag](auto action) {
        return winrt::box_value(Input::PointerEventHandler{
            [&errors, drag, action](IInspectable const& sender, Input::PointerRoutedEventArgs const& args) {
                errors.Guard(ErrorContext, [&] { action(*drag, sender.as<ItemsRepeater>(), args); });
            }});
    };
    // Buttons mark these events as handled, but they are needed here as well.
    constexpr bool HandledToo = true;
    tiles.AddHandler(UIElement::PointerPressedEvent(),
                     onPointer([](TileDrag& state, ItemsRepeater const& view, auto const& args) {
                         const auto point = args.GetCurrentPoint(view);
                         if (point.Properties().IsLeftButtonPressed())
                         {
                             state.Press(view, point.Position());
                         }
                     }),
                     HandledToo);
    tiles.AddHandler(UIElement::PointerMovedEvent(),
                     onPointer([](TileDrag& state, ItemsRepeater const& view, auto const& args) {
                         if (state.Drag(view, args.GetCurrentPoint(view).Position(), args.Pointer()))
                         {
                             args.Handled(true);
                         }
                     }),
                     HandledToo);
    const auto release = onPointer([](TileDrag& state, ItemsRepeater const& view, auto const& args) {
        state.End(view);
        view.ReleasePointerCapture(args.Pointer());
    });
    tiles.AddHandler(UIElement::PointerReleasedEvent(), release, HandledToo);
    // Also raised for the button when the drag begins. Only the loss of the own capture ends it.
    tiles.AddHandler(UIElement::PointerCaptureLostEvent(),
                     onPointer([](TileDrag& state, ItemsRepeater const& view, auto const& args) {
                         if (args.OriginalSource() == view)
                         {
                             state.End(view);
                         }
                     }),
                     HandledToo);
    tiles.PreviewKeyDown([&errors, drag](IInspectable const& sender, Input::KeyRoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            const auto isDown = [](int key) { return GetKeyState(key) < 0; };
            const VirtualKey key = args.Key();
            const bool isBackward = key == VirtualKey::Left || key == VirtualKey::Up;
            const bool isForward = key == VirtualKey::Right || key == VirtualKey::Down;
            if ((!isBackward && !isForward) || !isDown(VK_CONTROL) || !isDown(VK_SHIFT) || drag->IsDragging())
            {
                return;
            }
            const auto view = sender.as<ItemsRepeater>();
            if (const auto tile = FindElementOf(view, args.OriginalSource()))
            {
                args.Handled(true);
                drag->MoveByKey(view, tile, isBackward ? -1 : 1);
            }
        });
    });
}

} // namespace skerry
