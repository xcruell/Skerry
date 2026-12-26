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

} // namespace skerry
