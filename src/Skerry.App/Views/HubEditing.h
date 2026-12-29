#pragma once

#include "Controls/HubLayout.h"
#include "Themes/IconProvider.h"
#include "ViewModels/HubViewModel.h"

namespace skerry
{

// Lets the user select, move and resize the tiles of the hub, with the mouse or the keyboard. Changing the
// order in HubPlacement::InOrder is the task of TileReordering, and there is no selection then.
class HubEditing : public std::enable_shared_from_this<HubEditing>
{
public:
    using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
    using Tile = HubViewModel::Tile;

    // outlines shows where the tiles go. It has to cover them.
    HubEditing(winrt::com_ptr<HubViewModel> hub, winrt::com_ptr<HubLayout> layout, IconProvider& icons,
               winrt::Microsoft::UI::Xaml::Controls::Canvas outlines, slipway::ErrorReporter& errors);

    // Covers the tile with a frame that can be dragged, and disables what is below.
    [[nodiscard]] FrameworkElement Wrap(const Tile& tile, FrameworkElement const& content);
    // Whether dragging this element changes the size of a tile.
    [[nodiscard]] static bool IsGrip(winrt::Microsoft::UI::Xaml::UIElement const& element);

    // Starts a new selection, or adds to the one before.
    void BeginSelection(bool keepsSelection);
    // Selects the tiles that rectangle touches, in addition to those that BeginSelection has kept.
    void SelectIn(const EntryGrid::Rectangle& rectangle);
    // Shows where a new tile goes. Nothing if bounds is empty.
    void ShowArrival(const std::optional<EntryGrid::Rectangle>& bounds) const;
    // What an action on this tile changes: all selected ones if it is one of them.
    [[nodiscard]] std::vector<Tile> GroupOf(const Tile& tile) const;

private:
    using Thumb = winrt::Microsoft::UI::Xaml::Controls::Primitives::Thumb;

    // While the mouse button is down.
    struct Drag
    {
        double x{};
        double y{};
    };
    // What Wrap has created for a tile. The view owns the elements.
    struct Frame
    {
        std::weak_ptr<HubItem> tile;
        winrt::weak_ref<FrameworkElement> element;
        winrt::weak_ref<Thumb> mover;
        winrt::Microsoft::UI::Xaml::Media::TranslateTransform offset;
    };

    [[nodiscard]] Thumb CreateMover(const Tile& tile);
    [[nodiscard]] Thumb CreateGrip(const Tile& tile);
    void ConnectKeys(Thumb const& mover, const Tile& tile);
    // dropped runs at the end, or clicked if the mouse did not move.
    struct DragActions
    {
        std::function<void(const Tile& tile, Drag distance)> dragging;
        std::function<void(const Tile& tile, Drag distance)> dropped;
        std::function<void(const Tile& tile)> clicked;
    };
    void ConnectDrag(Thumb const& thumb, const Tile& tile, DragActions actions);

    void Select(std::vector<Tile> tiles);
    // While the mouse is down, tiles only look moved.
    void ShowMoved(std::span<const Tile> group, Drag distance, std::optional<size_t> groupBelow);
    void ResetFrames();
    // The group below the middle of a tile that is being dragged, if the tile can go into it.
    [[nodiscard]] std::optional<size_t> GroupBelow(const Tile& tile, Drag distance) const;

    [[nodiscard]] HubOffset PermittedOffset(std::span<const Tile> group, HubOffset wanted) const;
    [[nodiscard]] HubOffset OffsetAfter(std::span<const Tile> group, Drag distance) const;
    [[nodiscard]] HubSpan SpanAfter(const Tile& tile, Drag distance) const;
    // Empty if the layout does not know a new tile yet.
    [[nodiscard]] std::optional<size_t> IndexOf(const Tile& tile) const;
    void ShowOutline(const Tile& tile, HubOffset offset, HubSpan span) const;
    void AddOutline(const EntryGrid::Rectangle& bounds) const;

    winrt::com_ptr<HubViewModel> m_hub;
    winrt::com_ptr<HubLayout> m_layout;
    IconProvider& m_icons;
    winrt::Microsoft::UI::Xaml::Controls::Canvas m_outlines;
    slipway::ErrorReporter& m_errors;
    std::vector<Frame> m_frames;
    std::vector<Tile> m_selected;
    // By BeginSelection.
    std::vector<Tile> m_kept;
};

} // namespace skerry
