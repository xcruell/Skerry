#include "EntryGrid.h"

#include <algorithm>
#include <cmath>

namespace skerry
{

namespace
{

// In cells. Dividing a position by the step may end just before the cell that begins there.
constexpr double Tolerance = 1e-6;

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
    const double first =
        std::clamp(std::floor((start - size) / step + Tolerance) + 1, 0.0, static_cast<double>(count));
    const double last =
        std::clamp(std::ceil(end / step - Tolerance) - 1, -1.0, static_cast<double>(count - 1));
    return {static_cast<int>(first), static_cast<int>(last)};
}

} // namespace

EntryGrid EntryGrid::Arrange(int count, double availableWidth, const GridMeasures& measures, double scale)
{
    const auto toPixels = [scale](double size) { return std::max(1.0, std::round(size * scale)); };
    const auto spacingToPixels = [scale](double size) { return std::max(0.0, std::round(size * scale)); };
    const double minWidth = toPixels(measures.minWidth);
    const double height = toPixels(measures.height);
    const double columnSpacing = spacingToPixels(measures.columnSpacing);
    // Unlimited while XAML asks how much space the entries would like to have.
    const double available =
        std::isfinite(availableWidth) ? std::max(1.0, std::floor(availableWidth * scale)) : minWidth;
    const double columns =
        measures.isSingleColumn
            ? 1
            : std::max(1.0, std::floor((available + columnSpacing) / (minWidth + columnSpacing)));
    const double width =
        measures.isSingleColumn || measures.fillsWidth
            ? std::max(1.0, std::floor((available + columnSpacing) / columns - columnSpacing))
            : std::min(minWidth, available);
    return {.count = count,
            .columns = static_cast<int>(columns),
            .width = width / scale,
            .height = height / scale,
            .columnStep = (width + columnSpacing) / scale,
            .rowStep = (height + spacingToPixels(measures.rowSpacing)) / scale};
}

double EntryGrid::TotalWidth() const
{
    return count == 0 ? 0 : (std::min(count, columns) - 1) * columnStep + width;
}

double EntryGrid::TotalHeight() const
{
    return count == 0 ? 0 : BoundsOf(count - 1).bottom;
}

std::optional<int> EntryGrid::IndexAt(double x, double y) const
{
    if (count == 0 || columnStep <= 0 || rowStep <= 0 || x < 0 || y < 0)
    {
        return std::nullopt;
    }
    const double column = std::floor(x / columnStep + Tolerance);
    const double row = std::floor(y / rowStep + Tolerance);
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
    // Without a size, nothing has been arranged yet.
    if (count == 0 || columnStep <= 0 || rowStep <= 0)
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
