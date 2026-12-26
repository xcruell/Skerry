#include "pch.h"
#include "Controls/SelectionRectangle.h"

#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;

namespace
{

constexpr const wchar_t* ErrorContext = L"Selection rectangle";
constexpr std::chrono::milliseconds ScrollInterval{16};

// The state of one list, shared by its event handlers. The list is passed in, because owning it here would
// keep it alive forever.
class RectangleDrag
{
public:
    RectangleDrag(FrameworkElement frame, SelectionRectangleHost host)
        : m_frame{std::move(frame)}, m_host{std::move(host)}
    {
    }

    void Press(ItemsView const& list, Input::PointerRoutedEventArgs const& args)
    {
        m_place = m_host.placeOf(args);
        m_position = args.GetCurrentPoint(list).Position();
        m_start = ToContent(list, m_position);
        m_keepsSelection = (args.KeyModifiers() & winrt::Windows::System::VirtualKeyModifiers::Control) !=
                           winrt::Windows::System::VirtualKeyModifiers::None;
    }

    // Returns whether a rectangle is being drawn.
    bool Move(ItemsView const& list, Input::PointerRoutedEventArgs const& args)
    {
        if (m_place == PressedPlace::Other)
        {
            return false;
        }
        m_position = args.GetCurrentPoint(list).Position();
        if (!m_isDrawing)
        {
            const Point current = ToContent(list, m_position);
            if (std::hypot(current.X - m_start.X, current.Y - m_start.Y) <
                static_cast<float>(slipway::ThemeResource<double>(L"DragThreshold")))
            {
                return false;
            }
            Begin(list, args);
        }
        Update(list);
        return true;
    }

    // Goes on scrolling while the mouse rests at the edge.
    void Scroll(ItemsView const& list)
    {
        if (!m_isDrawing)
        {
            return;
        }
        const double edge = slipway::ThemeResource<double>(L"ScrollEdge");
        const double above = std::min(m_position.Y - edge, 0.0);
        const double below = std::max(m_position.Y - (list.ActualHeight() - edge), 0.0);
        if (above + below != 0)
        {
            list.ScrollView().ScrollBy(
                0, above + below,
                ScrollingScrollOptions{ScrollingAnimationMode::Disabled, ScrollingSnapPointsMode::Ignore});
        }
        Update(list);
    }

    void Release(ItemsView const& list)
    {
        if (!m_isDrawing && m_place == PressedPlace::Empty)
        {
            m_host.takeFocus();
            if (!m_keepsSelection)
            {
                list.DeselectAll();
            }
        }
        End();
    }

    void End()
    {
        m_place = PressedPlace::Other;
        m_isDrawing = false;
        m_frame.Visibility(Visibility::Collapsed);
    }

    [[nodiscard]] bool IsDrawing() const noexcept
    {
        return m_isDrawing;
    }

private:
    // From a position in the visible area to one that scrolls along with the entries.
    [[nodiscard]] static Point ToContent(ItemsView const& list, Point position)
    {
        return list.TransformToVisual(list.ScrollView().Content()).TransformPoint(position);
    }

    void Begin(ItemsView const& list, Input::PointerRoutedEventArgs const& args)
    {
        // Takes the mouse away from the entry, which then no longer counts it as a click.
        if (const auto pressed = args.OriginalSource().try_as<UIElement>())
        {
            pressed.ReleasePointerCaptures();
        }
        list.CapturePointer(args.Pointer());
        m_isDrawing = true;
        m_host.takeFocus();
        m_grid = m_host.grid();
        m_covered.clear();
        m_kept.clear();
        if (!m_keepsSelection)
        {
            list.DeselectAll();
            return;
        }
        for (int index = 0; index < m_grid.count; ++index)
        {
            if (list.IsSelected(index))
            {
                m_kept.insert(index);
            }
        }
    }

    void Update(ItemsView const& list)
    {
        const EntryGrid grid = m_host.grid();
        if (grid.count != m_grid.count)
        {
            // The entries have changed in the meantime.
            End();
            return;
        }
        m_grid = grid;
        const Point end = ToContent(list, m_position);
        auto covered = m_grid.EntriesIn({m_start.X, m_start.Y, end.X, end.Y});
        if (covered != m_covered)
        {
            m_host.select([&] {
                ForEachMissing(covered, m_covered, [&](int index) { list.Select(index); });
                ForEachMissing(m_covered, covered, [&](int index) {
                    if (!m_kept.contains(index))
                    {
                        list.Deselect(index);
                    }
                });
            });
            m_covered = std::move(covered);
        }
        ShowFrame(list, end);
    }

    // Calls function for everything in entries that is not in others. Both are sorted.
    template <typename Function>
    static void ForEachMissing(const std::vector<int>& entries, const std::vector<int>& others,
                               Function function)
    {
        std::vector<int> missing;
        std::ranges::set_difference(entries, others, std::back_inserter(missing));
        std::ranges::for_each(missing, function);
    }

    void ShowFrame(ItemsView const& list, Point end) const
    {
        const Point origin = ToContent(list, {0, 0});
        const auto limit = [](float position, double size) {
            return std::clamp(static_cast<double>(position), 0.0, size);
        };
        // Lists, because minmax would return references to values that no longer exist.
        const auto [left, right] = std::minmax(
            {limit(m_start.X - origin.X, list.ActualWidth()), limit(end.X - origin.X, list.ActualWidth())});
        const auto [top, bottom] = std::minmax(
            {limit(m_start.Y - origin.Y, list.ActualHeight()), limit(end.Y - origin.Y, list.ActualHeight())});
        Canvas::SetLeft(m_frame, left);
        Canvas::SetTop(m_frame, top);
        m_frame.Width(right - left);
        m_frame.Height(bottom - top);
        m_frame.Visibility(Visibility::Visible);
    }

    FrameworkElement m_frame;
    SelectionRectangleHost m_host;
    PressedPlace m_place{PressedPlace::Other};
    bool m_isDrawing{};
    bool m_keepsSelection{};
    // Scrolls along with the entries.
    Point m_start{};
    // Of the mouse in the visible area.
    Point m_position{};
    EntryGrid m_grid;
    std::vector<int> m_covered;
    // Selected before, and not to be deselected.
    std::unordered_set<int> m_kept;
};

} // namespace

void EnableSelectionRectangle(ItemsView const& list, FrameworkElement const& frame,
                              slipway::ErrorReporter& errors, SelectionRectangleHost host)
{
    const auto drag = std::make_shared<RectangleDrag>(frame, std::move(host));
    const auto timer = list.DispatcherQueue().CreateTimer();
    timer.Interval(ScrollInterval);
    timer.Tick([&errors, drag, weakList = winrt::make_weak(list)](auto const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            const auto view = weakList.get();
            if (view && drag->IsDrawing())
            {
                drag->Scroll(view);
            }
            else
            {
                sender.Stop();
            }
        });
    });

    const auto onPointer = [&errors, drag](auto action) {
        return winrt::box_value(Input::PointerEventHandler{
            [&errors, drag, action](IInspectable const& sender, Input::PointerRoutedEventArgs const& args) {
                errors.Guard(ErrorContext, [&] { action(*drag, sender.as<ItemsView>(), args); });
            }});
    };
    // Entries mark these events as handled, but they are needed here as well.
    constexpr bool HandledToo = true;
    list.AddHandler(UIElement::PointerPressedEvent(),
                    onPointer([](RectangleDrag& state, ItemsView const& view, auto const& args) {
                        const auto point = args.GetCurrentPoint(view);
                        // Fingers scroll instead.
                        if (point.PointerDeviceType() ==
                                winrt::Microsoft::UI::Input::PointerDeviceType::Mouse &&
                            point.Properties().IsLeftButtonPressed())
                        {
                            state.Press(view, args);
                        }
                    }),
                    HandledToo);
    list.AddHandler(UIElement::PointerMovedEvent(),
                    onPointer([timer](RectangleDrag& state, ItemsView const& view, auto const& args) {
                        if (state.Move(view, args))
                        {
                            args.Handled(true);
                            if (!timer.IsRunning())
                            {
                                timer.Start();
                            }
                        }
                    }),
                    HandledToo);
    list.AddHandler(UIElement::PointerReleasedEvent(),
                    onPointer([](RectangleDrag& state, ItemsView const& view, auto const& args) {
                        state.Release(view);
                        view.ReleasePointerCapture(args.Pointer());
                    }),
                    HandledToo);
    // Also raised for the entry when drawing begins. Only the loss of the own capture ends it.
    list.AddHandler(UIElement::PointerCaptureLostEvent(),
                    onPointer([](RectangleDrag& state, ItemsView const& view, auto const& args) {
                        if (args.OriginalSource() == view)
                        {
                            state.End();
                        }
                    }),
                    HandledToo);
}

} // namespace skerry
