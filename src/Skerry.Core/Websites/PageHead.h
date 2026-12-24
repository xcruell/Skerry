#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace skerry
{

// The addresses of the icons that a page names in its head, best first. They may be relative. Leaves out
// formats that Windows cannot decode.
[[nodiscard]] std::vector<std::string> FindIconLinks(std::string_view html);

struct PageNames
{
    // What browsers show in the tab.
    std::string title;
    // The name of the whole website.
    std::string site;
};

// How a page calls itself in its head. Empty texts if it does not say so.
[[nodiscard]] PageNames FindPageNames(std::string_view html);

} // namespace skerry
