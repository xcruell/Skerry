#pragma once

#include <optional>
#include <vector>

namespace skerry
{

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

    // Empty between the entries and outside of them.
    [[nodiscard]] std::optional<int> IndexAt(double x, double y) const;
    // In ascending order. The sides of area may be swapped.
    [[nodiscard]] std::vector<int> EntriesIn(const Rectangle& area) const;
    [[nodiscard]] Rectangle BoundsOf(int index) const;
};

} // namespace skerry
