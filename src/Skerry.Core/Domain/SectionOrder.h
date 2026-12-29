#pragma once

#include <string>
#include <vector>

namespace skerry
{

// All known ids, in the order that the user has chosen. The ones that chosen lacks, for example because an
// update has added them, come last. Ids that are not known any more are left out.
[[nodiscard]] std::vector<std::wstring> CompleteOrder(const std::vector<std::wstring>& chosen,
                                                      const std::vector<std::wstring>& known);

} // namespace skerry
