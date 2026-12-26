#include "Domain/SectionOrder.h"

#include <algorithm>

namespace skerry
{

std::vector<std::wstring> CompleteOrder(const std::vector<std::wstring>& chosen,
                                        const std::vector<std::wstring>& known)
{
    std::vector<std::wstring> order;
    const auto add = [&](const std::wstring& id) {
        if (std::ranges::find(known, id) != known.end() && std::ranges::find(order, id) == order.end())
        {
            order.push_back(id);
        }
    };
    std::ranges::for_each(chosen, add);
    std::ranges::for_each(known, add);
    return order;
}

std::vector<std::wstring> MergeOrder(const std::vector<std::wstring>& chosen,
                                     const std::vector<std::wstring>& known)
{
    std::vector<std::wstring> order;
    for (const std::wstring& id : chosen)
    {
        if (std::ranges::find(known, id) != known.end() && std::ranges::find(order, id) == order.end())
        {
            order.push_back(id);
        }
    }
    auto position = order.begin();
    for (const std::wstring& id : known)
    {
        const auto found = std::ranges::find(order, id);
        position = (found == order.end() ? order.insert(position, id) : found) + 1;
    }
    return order;
}

} // namespace skerry
