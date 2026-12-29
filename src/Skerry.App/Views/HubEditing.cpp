#include "pch.h"
#include "Views/HubEditing.h"

#include "Slipway/Controls/StyledElements.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using Primitives::Thumb;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::System::VirtualKey;

namespace
{

constexpr const wchar_t* ErrorContext = L"Edit hub";
constexpr const wchar_t* GripName = L"Grip";

} // namespace

HubEditing::HubEditing(winrt::com_ptr<HubViewModel> hub, winrt::com_ptr<HubLayout> layout,
                       IconProvider& icons, Canvas outlines, slipway::ErrorReporter& errors)
    : m_hub{std::move(hub)}, m_layout{std::move(layout)}, m_icons{icons}, m_outlines{std::move(outlines)},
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
    remove.Style(slipway::ThemeResource<Style>(L"HubRemoveButtonStyle"));
    remove.Content(slipway::CreateIcon(m_icons.Get(Icon::Discard), L"RowIconSize"));
    Automation::AutomationProperties::SetName(remove, texts.remove());
    ToolTipService::SetToolTip(remove, winrt::box_value(winrt::hstring{texts.remove()}));
    remove.Click([hub = m_hub, weakTile = std::weak_ptr{tile}, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto target = weakTile.lock())
            {
                hub->Remove({&target, 1});
            }
        });
    });

    Grid frame;
    frame.Children().Append(disabled);
    const Thumb mover = CreateMover(tile);
    frame.Children().Append(mover);
    frame.Children().Append(CreateGrip(tile));
    frame.Children().Append(remove);

    // Also those of tiles that no longer exist.
    std::erase_if(m_frames, [&](const Frame& known) {
        const auto owner = known.tile.lock();
        return !owner || owner == tile;
    });
    m_frames.push_back({tile, winrt::make_weak(FrameworkElement{frame}), winrt::make_weak(mover), {}});
    frame.RenderTransform(m_frames.back().offset);
    // The new frame of a selected tile has to look like that.
    Select(m_selected);
    return frame;
}

Thumb HubEditing::CreateMover(const Tile& tile)
{
    Thumb mover;
    mover.Style(slipway::ThemeResource<Style>(L"HubMoverStyle"));
    Automation::AutomationProperties::SetName(mover, tile->name.empty() ? CurrentTexts().move()
                                                                        : tile->name.c_str());
    ConnectKeys(mover, tile);
    if (m_hub->Placement() == HubPlacement::Free)
    {
        ConnectDrag(mover, tile,
                    {.dragging =
                         [this](const Tile& target, Drag distance) {
                             const auto group = GroupOf(target);
                             if (group != m_selected && !m_selected.empty())
                             {
                                 Select({});
                             }
                             ShowMoved(group, distance, GroupBelow(target, distance));
                         },
                     .dropped =
                         [this](const Tile& target, Drag distance) {
                             const auto group = GroupOf(target);
                             if (const auto below = GroupBelow(target, distance))
                             {
                                 const Tile into = m_hub->Tiles()[*below];
                                 m_hub->PutInto(into, group);
                                 return;
                             }
                             m_hub->MoveBy(group, OffsetAfter(group, distance), m_layout->Grid());
                         },
                     .clicked =
                         [this](const Tile& target) {
                             const bool isControlDown = GetKeyState(VK_CONTROL) < 0;
                             BeginSelection(isControlDown);
                             auto selected = m_kept;
                             if (std::erase(selected, target) == 0)
                             {
                                 selected.push_back(target);
                             }
                             Select(std::move(selected));
                         }});
    }
    return mover;
}

Thumb HubEditing::CreateGrip(const Tile& tile)
{
    Thumb grip;
    grip.Name(GripName);
    grip.Style(slipway::ThemeResource<Style>(L"HubGripStyle"));
    ConnectDrag(grip, tile,
                {.dragging =
                     [this](const Tile& target, Drag distance) {
                         m_outlines.Children().Clear();
                         ShowOutline(target, {}, SpanAfter(target, distance));
                     },
                 .dropped =
                     [this](const Tile& target, Drag distance) {
                         m_hub->Resize(target, SpanAfter(target, distance), m_layout->Grid());
                     },
                 .clicked = [](auto&&) {}});
    return grip;
}

void HubEditing::ConnectDrag(Thumb const& thumb, const Tile& tile, DragActions actions)
{
    // The handlers of the tiles must not keep this object alive, and must not run without it.
    const auto guarded = [weakSelf = weak_from_this(), weakTile = std::weak_ptr{tile},
                          &errors = m_errors](auto action) {
        const auto self = weakSelf.lock();
        const auto target = weakTile.lock();
        if (self && target)
        {
            errors.Guard(ErrorContext, [&] { action(*self, target); });
        }
    };
    const auto distance = std::make_shared<Drag>();
    const auto shared = std::make_shared<const DragActions>(std::move(actions));
    thumb.DragStarted([distance](auto&&, auto&&) { *distance = {}; });
    thumb.DragDelta([distance, guarded, shared](auto&&, Primitives::DragDeltaEventArgs const& args) {
        distance->x += args.HorizontalChange();
        distance->y += args.VerticalChange();
        guarded([&](HubEditing&, const Tile& target) { shared->dragging(target, *distance); });
    });
    thumb.DragCompleted([distance, guarded, shared](auto&&, Primitives::DragCompletedEventArgs const& args) {
        guarded([&](HubEditing& self, const Tile& target) {
            self.ResetFrames();
            if (args.Canceled())
            {
                return;
            }
            const bool hasMoved = distance->x != 0 || distance->y != 0;
            hasMoved ? shared->dropped(target, *distance) : shared->clicked(target);
        });
    });
}

void HubEditing::BeginSelection(bool keepsSelection)
{
    m_kept = keepsSelection ? m_selected : std::vector<Tile>{};
    Select(m_kept);
}

void HubEditing::SelectIn(const EntryGrid::Rectangle& rectangle)
{
    const auto& tiles = m_hub->Tiles();
    auto selected = m_kept;
    for (const size_t index : m_layout->Grid().TilesIn(rectangle))
    {
        if (index < tiles.size() && std::ranges::find(selected, tiles[index]) == selected.end())
        {
            selected.push_back(tiles[index]);
        }
    }
    Select(std::move(selected));
}

void HubEditing::Select(std::vector<Tile> tiles)
{
    m_selected = std::move(tiles);
    const auto normal = slipway::ThemeResource<Style>(L"HubMoverStyle");
    const auto selected = slipway::ThemeResource<Style>(L"HubSelectedMoverStyle");
    for (const Frame& frame : m_frames)
    {
        if (const auto mover = frame.mover.get())
        {
            const bool isSelected = std::ranges::find(m_selected, frame.tile.lock()) != m_selected.end();
            const auto& style = isSelected ? selected : normal;
            if (mover.Style() != style)
            {
                mover.Style(style);
            }
        }
    }
}

std::vector<HubEditing::Tile> HubEditing::GroupOf(const Tile& tile) const
{
    if (std::ranges::find(m_selected, tile) == m_selected.end())
    {
        return {tile};
    }
    // Some of them may have been removed.
    const auto& tiles = m_hub->Tiles();
    std::vector<Tile> group;
    std::ranges::copy_if(m_selected, std::back_inserter(group), [&](const Tile& selected) {
        return std::ranges::find(tiles, selected) != tiles.end();
    });
    return group;
}

std::optional<size_t> HubEditing::GroupBelow(const Tile& tile, Drag distance) const
{
    const auto index = IndexOf(tile);
    if (!index || !CanBeInGroup(tile->kind))
    {
        return std::nullopt;
    }
    const auto& place = m_layout->Grid().places[*index];
    const double x = (place.left + place.right) / 2 + distance.x;
    const double y = (place.top + place.bottom) / 2 + distance.y;
    const auto& tiles = m_hub->Tiles();
    for (const size_t below : m_layout->Grid().TilesIn({x, y, x, y}))
    {
        if (below < tiles.size() && tiles[below]->kind == HubItemKind::Group)
        {
            return below;
        }
    }
    return std::nullopt;
}

void HubEditing::ShowMoved(std::span<const Tile> group, Drag distance, std::optional<size_t> groupBelow)
{
    const HubOffset offset = OffsetAfter(group, distance);
    m_outlines.Children().Clear();
    if (groupBelow)
    {
        AddOutline(m_layout->Grid().places[*groupBelow]);
    }
    else
    {
        for (const Tile& tile : group)
        {
            ShowOutline(tile, offset, tile->span);
        }
    }
    for (const Frame& frame : m_frames)
    {
        const auto element = frame.element.get();
        if (element && std::ranges::find(group, frame.tile.lock()) != group.end())
        {
            frame.offset.X(distance.x);
            frame.offset.Y(distance.y);
            Canvas::SetZIndex(element, 1);
        }
    }
}

void HubEditing::ResetFrames()
{
    m_outlines.Children().Clear();
    for (const Frame& frame : m_frames)
    {
        frame.offset.X(0);
        frame.offset.Y(0);
        if (const auto element = frame.element.get())
        {
            Canvas::SetZIndex(element, 0);
        }
    }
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
                self->m_hub->Remove(self->GroupOf(target));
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
                const auto group = self->GroupOf(target);
                self->m_hub->MoveBy(group, self->PermittedOffset(group, {x, y}), grid);
            }
        });
    });
}

std::optional<size_t> HubEditing::IndexOf(const Tile& tile) const
{
    const auto& tiles = m_hub->Tiles();
    const auto index = static_cast<size_t>(std::ranges::find(tiles, tile) - tiles.begin());
    return index < tiles.size() && index < m_layout->Grid().cells.size() ? std::optional{index}
                                                                         : std::nullopt;
}

HubOffset HubEditing::PermittedOffset(std::span<const Tile> group, HubOffset wanted) const
{
    std::vector<HubItem> items;
    for (const Tile& tile : group)
    {
        if (const auto index = IndexOf(tile))
        {
            items.push_back(
                {.kind = tile->kind, .span = tile->span, .place = m_layout->Grid().cells[*index]});
        }
    }
    return skerry::PermittedOffset(items, m_layout->Grid().columns, wanted);
}

HubOffset HubEditing::OffsetAfter(std::span<const Tile> group, Drag distance) const
{
    const double step = m_layout->Step();
    return PermittedOffset(group, {static_cast<int>(std::lround(distance.x / step)),
                                   static_cast<int>(std::lround(distance.y / step))});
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

void HubEditing::ShowOutline(const Tile& tile, HubOffset offset, HubSpan span) const
{
    const auto index = IndexOf(tile);
    if (!index)
    {
        return;
    }
    // Relative to the place of today, because headings shift the rows below them.
    const auto& place = m_layout->Grid().places[*index];
    const double step = m_layout->Step();
    const double spacing = slipway::ThemeResource<double>(L"HubSpacing");
    const double left = place.left + offset.columns * step;
    const double top = place.top + offset.rows * step;
    AddOutline({left, top, left + std::min(span.columns, m_layout->Grid().columns) * step - spacing,
                top + span.rows * step - spacing});
}

void HubEditing::ShowArrival(const std::optional<EntryGrid::Rectangle>& bounds) const
{
    m_outlines.Children().Clear();
    if (bounds)
    {
        AddOutline(*bounds);
    }
}

void HubEditing::AddOutline(const EntryGrid::Rectangle& bounds) const
{
    Border outline;
    outline.Style(slipway::ThemeResource<Style>(L"HubOutlineStyle"));
    Canvas::SetLeft(outline, bounds.left);
    Canvas::SetTop(outline, bounds.top);
    outline.Width(bounds.right - bounds.left);
    outline.Height(bounds.bottom - bounds.top);
    m_outlines.Children().Append(outline);
}

} // namespace skerry
