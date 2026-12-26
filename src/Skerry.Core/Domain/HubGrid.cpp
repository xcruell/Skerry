#include "HubGrid.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace skerry
{

namespace
{

// Remembers which cells are taken. Has no end at the bottom.
class Cells
{
public:
    explicit Cells(int columns) : m_columns{columns} {}

    [[nodiscard]] HubPlace TakeFirst(HubSpan span)
    {
        for (int row = 0;; ++row)
        {
            for (int column = 0; column + span.columns <= m_columns; ++column)
            {
                if (IsFree({column, row}, span))
                {
                    return Take({column, row}, span);
                }
            }
        }
    }

    [[nodiscard]] HubPlace TakeNearest(HubPlace wanted, HubSpan span)
    {
        // There is always space directly below the last tile.
        HubPlace nearest{std::clamp(wanted.column, 0, m_columns - span.columns),
                         std::max(wanted.row, Rows())};
        const auto distance = [&](HubPlace place) {
            return std::abs(place.column - wanted.column) + std::abs(place.row - wanted.row);
        };
        for (int row = 0; row <= Rows(); ++row)
        {
            for (int column = 0; column + span.columns <= m_columns; ++column)
            {
                if (distance({column, row}) < distance(nearest) && IsFree({column, row}, span))
                {
                    nearest = {column, row};
                }
            }
        }
        // Its own place may lie far below all others.
        const HubPlace inside{std::clamp(wanted.column, 0, m_columns - span.columns), wanted.row};
        return Take(IsFree(inside, span) && distance(inside) <= distance(nearest) ? inside : nearest, span);
    }

    [[nodiscard]] int Rows() const noexcept
    {
        return static_cast<int>(m_taken.size()) / m_columns;
    }

private:
    [[nodiscard]] size_t IndexOf(int column, int row) const noexcept
    {
        return static_cast<size_t>(row) * static_cast<size_t>(m_columns) + static_cast<size_t>(column);
    }

    [[nodiscard]] bool IsFree(HubPlace place, HubSpan span) const
    {
        for (int row = place.row; row < std::min(place.row + span.rows, Rows()); ++row)
        {
            for (int column = place.column; column < place.column + span.columns; ++column)
            {
                if (m_taken[IndexOf(column, row)])
                {
                    return false;
                }
            }
        }
        return true;
    }

    HubPlace Take(HubPlace place, HubSpan span)
    {
        m_taken.resize(std::max(m_taken.size(), IndexOf(0, place.row + span.rows)));
        for (int row = place.row; row < place.row + span.rows; ++row)
        {
            for (int column = place.column; column < place.column + span.columns; ++column)
            {
                m_taken[IndexOf(column, row)] = true;
            }
        }
        return place;
    }

    int m_columns;
    // Row by row.
    std::vector<bool> m_taken;
};

// In a narrow window, a wide tile becomes smaller.
HubSpan FittingSpan(const HubItem& item, int columns)
{
    HubSpan span = PermittedSpan(item.kind, item.span);
    span.columns = std::min(span.columns, columns);
    return span;
}

EntryGrid::Rectangle Bounds(HubPlace cell, HubSpan span, double top, const HubMeasures& measures)
{
    const double step = measures.cell + measures.spacing;
    const double left = cell.column * step;
    const double itemTop = top + cell.row * step;
    return {left, itemTop, left + span.columns * step - measures.spacing,
            itemTop + span.rows * step - measures.spacing};
}

void ArrangeInOrder(HubGrid& grid, std::span<const HubItem> items, const HubMeasures& measures)
{
    const double step = measures.cell + measures.spacing;
    double top = 0;
    // Those between two headings.
    Cells group{grid.columns};
    const auto finishGroup = [&] {
        top += group.Rows() * step;
        group = Cells{grid.columns};
    };
    for (const HubItem& item : items)
    {
        if (item.kind == HubItemKind::Heading)
        {
            finishGroup();
            grid.cells.push_back({});
            grid.places.push_back(
                {0, top, grid.columns * step - measures.spacing, top + measures.headingHeight});
            top += measures.headingHeight + measures.spacing;
            continue;
        }
        const HubSpan span = FittingSpan(item, grid.columns);
        grid.cells.push_back(group.TakeFirst(span));
        grid.places.push_back(Bounds(grid.cells.back(), span, top, measures));
    }
    finishGroup();
    grid.height = std::max(0.0, top - measures.spacing);
}

} // namespace

HubSpan PermittedSpan(HubItemKind kind, HubSpan wanted) noexcept
{
    const bool needsWidth = kind == HubItemKind::Drives || kind == HubItemKind::Recent ||
                            kind == HubItemKind::Heading || kind == HubItemKind::System;
    return {std::clamp(wanted.columns, needsWidth ? 2 : 1, LargestHubSpan),
            std::clamp(wanted.rows, 1, LargestHubSpan)};
}

std::vector<HubPlace> PlaceFreely(std::span<const HubItem> items, int columns, std::span<const size_t> first)
{
    std::vector<HubPlace> places(items.size());
    Cells cells{columns};
    const auto place = [&](size_t index) {
        const HubSpan span = FittingSpan(items[index], columns);
        const auto& wanted = items[index].place;
        places[index] =
            wanted ? cells.TakeNearest({std::max(wanted->column, 0), std::clamp(wanted->row, 0, LastHubRow)},
                                       span)
                   : cells.TakeFirst(span);
    };
    std::ranges::for_each(first, place);
    // Tiles without a place fill the gaps that the others leave.
    for (const bool hasPlace : {true, false})
    {
        for (size_t index = 0; index < items.size(); ++index)
        {
            if (std::ranges::find(first, index) == first.end() && items[index].place.has_value() == hasPlace)
            {
                place(index);
            }
        }
    }
    return places;
}

HubOffset PermittedOffset(std::span<const HubItem> group, int columns, HubOffset wanted)
{
    if (group.empty())
    {
        return {};
    }
    int left = columns;
    int right = 0;
    int top = LastHubRow;
    int bottom = 0;
    for (const HubItem& item : group)
    {
        const HubPlace place = item.place.value();
        left = std::min(left, place.column);
        right = std::max(right, place.column + FittingSpan(item, columns).columns);
        top = std::min(top, place.row);
        bottom = std::max(bottom, place.row);
    }
    return {std::clamp(wanted.columns, -left, std::max(-left, columns - right)),
            std::clamp(wanted.rows, -top, std::max(-top, LastHubRow - bottom))};
}

std::vector<size_t> HubGrid::TilesIn(const EntryGrid::Rectangle& rectangle) const
{
    const auto [left, right] = std::minmax(rectangle.left, rectangle.right);
    const auto [top, bottom] = std::minmax(rectangle.top, rectangle.bottom);
    std::vector<size_t> tiles;
    for (size_t index = 0; index < places.size(); ++index)
    {
        const EntryGrid::Rectangle& place = places[index];
        if (place.left < right && place.right > left && place.top < bottom && place.bottom > top)
        {
            tiles.push_back(index);
        }
    }
    return tiles;
}

HubGrid HubGrid::Arrange(std::span<const HubItem> items, double availableWidth, const HubMeasures& measures,
                         HubPlacement placement)
{
    const double step = measures.cell + measures.spacing;
    // Every kind of tile has space. While XAML asks for the preferred size, the width is unlimited.
    constexpr int FewestColumns = 2;
    constexpr double MostColumns = 100;
    const double fitting = std::isfinite(availableWidth) && step > 0
                               ? std::floor((availableWidth + measures.spacing) / step)
                               : FewestColumns;
    HubGrid grid{.columns = static_cast<int>(std::clamp<double>(fitting, FewestColumns, MostColumns))};
    if (placement == HubPlacement::InOrder)
    {
        ArrangeInOrder(grid, items, measures);
        return grid;
    }
    grid.cells = PlaceFreely(items, grid.columns);
    for (size_t index = 0; index < items.size(); ++index)
    {
        grid.places.push_back(
            Bounds(grid.cells[index], FittingSpan(items[index], grid.columns), 0, measures));
        grid.height = std::max(grid.height, grid.places.back().bottom);
    }
    return grid;
}

HubArrival ArriveAt(std::span<const HubItem> items, double x, double y, double availableWidth,
                    const HubMeasures& measures, HubPlacement placement)
{
    const HubGrid grid = HubGrid::Arrange(items, availableWidth, measures, placement);
    if (placement == HubPlacement::Free)
    {
        const double step = measures.cell + measures.spacing;
        const HubPlace place{static_cast<int>(std::clamp<double>(std::floor(x / step), 0, grid.columns - 1)),
                             static_cast<int>(std::clamp<double>(std::floor(y / step), 0, LastHubRow))};
        return {items.size(), place, Bounds(place, {1, 1}, 0, measures)};
    }
    // The space between two tiles belongs to the first one.
    const auto below = std::ranges::find_if(grid.places, [&](const EntryGrid::Rectangle& tile) {
        return x >= tile.left && x < tile.right + measures.spacing && y >= tile.top &&
               y < tile.bottom + measures.spacing;
    });
    const auto index = static_cast<size_t>(below - grid.places.begin());
    std::vector<HubItem> all{items.begin(), items.end()};
    all.insert(all.begin() + static_cast<ptrdiff_t>(index), HubItem{.kind = HubItemKind::Folder});
    return {index, std::nullopt, HubGrid::Arrange(all, availableWidth, measures, placement).places[index]};
}

} // namespace skerry
