#include "EntryGrid.h"

#include <algorithm>
#include <cmath>

namespace skerry
{

namespace
{

struct Range
{
    int first{};
    // Before first if the range is empty.
    int last{};
};

// Which of count cells touch the distance from start to end.
Range CellsBetween(double start, double end, double size, double step, int count)
{
    // Limited before the conversion, because the distance may be far larger than any int.
    const double first = std::clamp(std::floor((start - size) / step) + 1, 0.0, static_cast<double>(count));
    const double last = std::clamp(std::ceil(end / step) - 1, -1.0, static_cast<double>(count - 1));
    return {static_cast<int>(first), static_cast<int>(last)};
}

} // namespace

std::optional<int> EntryGrid::IndexAt(double x, double y) const
{
    if (count == 0 || x < 0 || y < 0)
    {
        return std::nullopt;
    }
    const double column = std::floor(x / columnStep);
    const double row = std::floor(y / rowStep);
    if (column >= columns || x - column * columnStep >= width || y - row * rowStep >= height)
    {
        return std::nullopt;
    }
    const double index = row * columns + column;
    return index < count ? std::optional{static_cast<int>(index)} : std::nullopt;
}

std::vector<int> EntryGrid::EntriesIn(const Rectangle& area) const
{
    std::vector<int> entries;
    if (count == 0)
    {
        return entries;
    }
    const auto [left, right] = std::minmax(area.left, area.right);
    const auto [top, bottom] = std::minmax(area.top, area.bottom);
    const int rowCount = (count + columns - 1) / columns;
    const Range columnRange = CellsBetween(left, right, width, columnStep, columns);
    const Range rowRange = CellsBetween(top, bottom, height, rowStep, rowCount);
    for (int row = rowRange.first; row <= rowRange.last; ++row)
    {
        for (int column = columnRange.first; column <= columnRange.last; ++column)
        {
            if (const int index = row * columns + column; index < count)
            {
                entries.push_back(index);
            }
        }
    }
    return entries;
}

EntryGrid::Rectangle EntryGrid::BoundsOf(int index) const
{
    const double left = (index % columns) * columnStep;
    const double top = (index / columns) * rowStep;
    return {left, top, left + width, top + height};
}

} // namespace skerry
