#pragma once

#include <vector>

namespace skerry
{

// A section of the sidebar that wants to be as high as wanted, but accepts everything down to minimum.
struct SectionWish
{
    double wanted{};
    double minimum{};
};

// Divides the height among sections that lie below each other. If it is not enough, the upper ones shrink
// first. smallestRest always remains free, if the minimum heights permit that.
[[nodiscard]] std::vector<double> DivideHeight(double available, double smallestRest,
                                               const std::vector<SectionWish>& sections);

} // namespace skerry
