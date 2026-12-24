#include "Domain/SectionHeights.h"

#include <algorithm>

namespace skerry
{

std::vector<double> DivideHeight(double available, double smallestRest,
                                 const std::vector<SectionWish>& sections)
{
    std::vector<double> heights;
    double missing = smallestRest - available;
    for (const SectionWish& section : sections)
    {
        heights.push_back(std::max(section.wanted, section.minimum));
        missing += heights.back();
    }
    for (size_t index = 0; index < sections.size() && missing > 0; ++index)
    {
        const double given = std::min(missing, heights[index] - sections[index].minimum);
        heights[index] -= given;
        missing -= given;
    }
    return heights;
}

} // namespace skerry
