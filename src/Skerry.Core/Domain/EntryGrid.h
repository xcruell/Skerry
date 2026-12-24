#pragma once

#include <optional>
#include <vector>

namespace skerry
{

// What the entries of a grid should look like, in units that do not depend on the scale of the screen.
struct GridMeasures
{
    // A row gets as many entries as have space with this width.
    double minWidth{};
    double height{};
    // Between the columns and the rows.
    double columnSpacing{};
    double rowSpacing{};
    // Widens the entries, so that no space remains on the right.
    bool fillsWidth{};
    // One entry per row, as wide as possible.
    bool isSingleColumn{};

    [[nodiscard]] bool operator==(const GridMeasures&) const = default;
};

// Where the entries of a folder lie: from left to right, then from top to bottom, all of the same size. Also
// knows the entries that are scrolled out of view and have no element. The first one lies at 0, 0.
struct EntryGrid
{
    struct Rectangle
    {
        double left{};
        double top{};
        double right{};
        double bottom{};
    };

    int count{};
    int columns{1};
    double width{};
    double height{};
    // From one entry to the next, including the space between them.
    double columnStep{};
    double rowStep{};

    // All sizes become whole pixels at this scale of the screen. Otherwise XAML would round them, and the
    // entries would lie elsewhere than calculated.
    [[nodiscard]] static EntryGrid Arrange(int count, double availableWidth, const GridMeasures& measures,
                                           double scale);

    [[nodiscard]] double TotalWidth() const;
    [[nodiscard]] double TotalHeight() const;
    // Empty between the entries and outside of them.
    [[nodiscard]] std::optional<int> IndexAt(double x, double y) const;
    // In ascending order. The sides of area may be swapped.
    [[nodiscard]] std::vector<int> EntriesIn(const Rectangle& area) const;
    [[nodiscard]] Rectangle BoundsOf(int index) const;
};

} // namespace skerry
