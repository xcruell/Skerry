#include "pch.h"
#include "Views/HubEditing.h"

#include "Controls/StyledElements.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::System::VirtualKey;
using Tile = HubViewModel::Tile;
using Primitives::Thumb;

namespace
{

constexpr const wchar_t* ErrorContext = L"Edit hub";
constexpr const wchar_t* GripName = L"Grip";

} // namespace

HubEditing::HubEditing(winrt::com_ptr<HubViewModel> hub, winrt::com_ptr<HubLayout> layout,
                       IconProvider& icons, FrameworkElement outline, ErrorReporter& errors)
    : m_hub{std::move(hub)}, m_layout{std::move(layout)}, m_icons{icons}, m_outline{std::move(outline)},
      m_errors{errors}
{
}

bool HubEditing::IsGrip(UIElement const& element)
{
    const auto thumb = element.try_as<Thumb>();
    return thumb && thumb.Name() == GripName;
}

HubEditing::FrameworkElement HubEditing::Wrap(const Tile& tile, FrameworkElement const& content)
{
    const Texts& texts = CurrentTexts();
    ContentControl disabled;
    disabled.HorizontalContentAlignment(HorizontalAlignment::Stretch);
    disabled.VerticalContentAlignment(VerticalAlignment::Stretch);
    disabled.Content(content);
    disabled.IsEnabled(false);

    Button remove;
    remove.Style(ThemeResource<Style>(L"HubRemoveButtonStyle"));
    remove.Content(CreateIcon(m_icons.Get(Icon::Discard), L"RowIconSize"));
    Automation::AutomationProperties::SetName(remove, texts.remove());
    ToolTipService::SetToolTip(remove, winrt::box_value(winrt::hstring{texts.remove()}));
    remove.Click([hub = m_hub, weakTile = std::weak_ptr{tile}, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto target = weakTile.lock())
            {
                hub->Remove(target);
            }
        });
    });

    Grid frame;
    frame.Children().Append(disabled);
    frame.Children().Append(CreateMover(tile, frame));
    frame.Children().Append(CreateGrip(tile));
    frame.Children().Append(remove);
    return frame;
}

Thumb HubEditing::CreateMover(const Tile& tile, FrameworkElement const& frame)
{
    Thumb mover;
    mover.Style(ThemeResource<Style>(L"HubMoverStyle"));
    Automation::AutomationProperties::SetName(mover, tile->name.empty() ? CurrentTexts().move()
                                                                        : tile->name.c_str());
    ConnectKeys(mover, tile);
    if (m_hub->Placement() == HubPlacement::Free)
    {
        // Follows the mouse until the tile gets its new place.
        const Media::TranslateTransform offset;
        frame.RenderTransform(offset);
        const std::weak_ptr weakTile{tile};
        ConnectDrag(
            mover,
            [this, weakTile, offset, weakFrame = winrt::make_weak(frame)](Drag distance) {
                const auto target = weakTile.lock();
                const auto moved = weakFrame.get();
                if (target && moved)
                {
                    offset.X(distance.x);
                    offset.Y(distance.y);
                    Canvas::SetZIndex(moved, 1);
                    ShowOutline(target, PlaceAfter(target, distance), target->span);
                }
            },
            [this, weakTile](Drag distance) {
                if (const auto target = weakTile.lock())
                {
                    m_hub->Place(target, PlaceAfter(target, distance), m_layout->Grid());
                }
            },
            [offset, weakFrame = winrt::make_weak(frame)] {
                offset.X(0);
                offset.Y(0);
                if (const auto moved = weakFrame.get())
                {
                    Canvas::SetZIndex(moved, 0);
                }
            });
    }
    return mover;
}

Thumb HubEditing::CreateGrip(const Tile& tile)
{
    Thumb grip;
    grip.Name(GripName);
    grip.Style(ThemeResource<Style>(L"HubGripStyle"));
    const std::weak_ptr weakTile{tile};
    ConnectDrag(
        grip,
        [this, weakTile](Drag distance) {
            if (const auto target = weakTile.lock())
            {
                ShowOutline(target, PlaceOf(target), SpanAfter(target, distance));
            }
        },
        [this, weakTile](Drag distance) {
            if (const auto target = weakTile.lock())
            {
                m_hub->Resize(target, SpanAfter(target, distance), m_layout->Grid());
            }
        },
        [] {});
    return grip;
}

void HubEditing::ConnectDrag(Thumb const& thumb, std::function<void(Drag)> dragging,
                             std::function<void(Drag)> dropped, std::function<void()> finished)
{
    // The handlers of the tiles must not keep this object alive, and must not run without it.
    const auto guarded = [weakSelf = weak_from_this(), &errors = m_errors](auto action) {
        if (const auto self = weakSelf.lock())
        {
            errors.Guard(ErrorContext, [&] { action(*self); });
        }
    };
    const auto distance = std::make_shared<Drag>();
    thumb.DragStarted([distance](auto&&, auto&&) { *distance = {}; });
    thumb.DragDelta([distance, guarded,
                     dragging = std::move(dragging)](auto&&, Primitives::DragDeltaEventArgs const& args) {
        distance->x += args.HorizontalChange();
        distance->y += args.VerticalChange();
        guarded([&](HubEditing&) { dragging(*distance); });
    });
    thumb.DragCompleted([distance, guarded, dropped = std::move(dropped), finished = std::move(finished)](
                            auto&&, Primitives::DragCompletedEventArgs const& args) {
        guarded([&](HubEditing& self) {
            self.HideOutline();
            finished();
            // Also raised for a simple click.
            const bool hasMoved = distance->x != 0 || distance->y != 0;
            if (hasMoved && !args.Canceled())
            {
                dropped(*distance);
            }
        });
    });
}

void HubEditing::ConnectKeys(Thumb const& mover, const Tile& tile)
{
    mover.KeyDown([weakSelf = weak_from_this(), weakTile = std::weak_ptr{tile},
                   &errors = m_errors](auto&&, Input::KeyRoutedEventArgs const& args) {
        const auto self = weakSelf.lock();
        const auto target = weakTile.lock();
        if (!self || !target)
        {
            return;
        }
        errors.Guard(ErrorContext, [&] {
            if (args.Key() == VirtualKey::Delete)
            {
                args.Handled(true);
                self->m_hub->Remove(target);
                return;
            }
            const auto isDown = [](int key) { return GetKeyState(key) < 0; };
            const int x = args.Key() == VirtualKey::Right ? 1 : args.Key() == VirtualKey::Left ? -1 : 0;
            const int y = args.Key() == VirtualKey::Down ? 1 : args.Key() == VirtualKey::Up ? -1 : 0;
            if ((x == 0 && y == 0) || !isDown(VK_SHIFT))
            {
                return;
            }
            // With Ctrl as well, the tile moves instead. In a fixed order, TileReordering has done that.
            const HubGrid& grid = self->m_layout->Grid();
            if (!isDown(VK_CONTROL))
            {
                args.Handled(true);
                self->m_hub->Resize(target, {target->span.columns + x, target->span.rows + y}, grid);
            }
            else if (self->m_hub->Placement() == HubPlacement::Free)
            {
                args.Handled(true);
                const HubPlace place = self->PlaceOf(target);
                self->m_hub->Place(target, {std::max(0, place.column + x), std::max(0, place.row + y)}, grid);
            }
        });
    });
}

HubPlace HubEditing::PlaceOf(const Tile& tile) const
{
    const auto& tiles = m_hub->Tiles();
    const auto index = static_cast<size_t>(std::ranges::find(tiles, tile) - tiles.begin());
    const auto& cells = m_layout->Grid().cells;
    // The layout may not know a new tile yet.
    return index < cells.size() ? cells[index] : HubPlace{};
}

HubPlace HubEditing::PlaceAfter(const Tile& tile, Drag distance) const
{
    const HubPlace start = PlaceOf(tile);
    const double step = m_layout->Step();
    const int lastColumn = std::max(0, m_layout->Grid().columns - tile->span.columns);
    return {std::clamp(start.column + static_cast<int>(std::lround(distance.x / step)), 0, lastColumn),
            std::max(0, start.row + static_cast<int>(std::lround(distance.y / step)))};
}

HubSpan HubEditing::SpanAfter(const Tile& tile, Drag distance) const
{
    const double step = m_layout->Step();
    const HubSpan wanted{tile->span.columns + static_cast<int>(std::lround(distance.x / step)),
                         tile->span.rows + static_cast<int>(std::lround(distance.y / step))};
    HubSpan span = PermittedSpan(tile->kind, wanted);
    span.columns = std::min(span.columns, m_layout->Grid().columns);
    return span;
}

void HubEditing::ShowOutline(const Tile& tile, HubPlace place, HubSpan span) const
{
    const auto& tiles = m_hub->Tiles();
    const auto index = static_cast<size_t>(std::ranges::find(tiles, tile) - tiles.begin());
    const HubGrid& grid = m_layout->Grid();
    if (index >= grid.places.size())
    {
        return;
    }
    // Relative to the place of today, because headings shift the rows below them.
    const double step = m_layout->Step();
    const double spacing = ThemeResource<double>(L"HubSpacing");
    Canvas::SetLeft(m_outline, grid.places[index].left + (place.column - grid.cells[index].column) * step);
    Canvas::SetTop(m_outline, grid.places[index].top + (place.row - grid.cells[index].row) * step);
    m_outline.Width(span.columns * step - spacing);
    m_outline.Height(span.rows * step - spacing);
    m_outline.Visibility(Visibility::Visible);
}

void HubEditing::HideOutline() const
{
    m_outline.Visibility(Visibility::Collapsed);
}

} // namespace skerry
