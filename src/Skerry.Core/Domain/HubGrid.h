#pragma once

#include <optional>
#include <span>
#include <vector>

#include "Domain/EntryGrid.h"
#include "Domain/HubItem.h"

namespace skerry
{

struct HubMeasures
{
    // The width and height of one cell.
    double cell{};
    double spacing{};
    // Of headings that take a whole row.
    double headingHeight{};
};

// Large enough for every screen, and small enough for damaged settings.
constexpr int LargestHubSpan = 12;
constexpr int LastHubRow = 500;
constexpr size_t MostHubPages = 50;

// Adjusts a size that the user or the settings file wants. A list needs more space than an icon.
[[nodiscard]] HubSpan PermittedSpan(HubItemKind kind, HubSpan wanted) noexcept;

// Where the tiles of the hub lie.
struct HubGrid
{
    // Both in the order of the tiles.
    std::vector<EntryGrid::Rectangle> places;
    std::vector<HubPlace> cells;
    double height{};
    int columns{};

    [[nodiscard]] static HubGrid Arrange(std::span<const HubItem> items, double availableWidth,
                                         const HubMeasures& measures, HubPlacement placement);
    // The indexes of all tiles that rectangle touches.
    [[nodiscard]] std::vector<size_t> TilesIn(const EntryGrid::Rectangle& rectangle) const;
};

// Where a new tile goes that the user drops on the hub.
struct HubArrival
{
    // Among the tiles.
    size_t index{};
    // Only for HubPlacement::Free.
    std::optional<HubPlace> place;
    EntryGrid::Rectangle bounds;
};
// x and y are measured from the first cell. With HubPlacement::InOrder, the new tile moves the one there
// away.
[[nodiscard]] HubArrival ArriveAt(std::span<const HubItem> items, double x, double y, double availableWidth,
                                  const HubMeasures& measures, HubPlacement placement);

// Finds places for HubPlacement::Free, so that nothing overlaps and nothing lies outside of the columns.
// Tiles go to the nearest free place if theirs is taken. Those in first get their places before all others.
[[nodiscard]] std::vector<HubPlace> PlaceFreely(std::span<const HubItem> items, int columns,
                                                std::span<const size_t> first = {});

// The part of wanted that tiles can move together without leaving the columns. All of them need a place.
[[nodiscard]] HubOffset PermittedOffset(std::span<const HubItem> group, int columns, HubOffset wanted);

} // namespace skerry
