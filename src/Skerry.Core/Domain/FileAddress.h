#pragma once

#include <string>
#include <string_view>

namespace skerry
{

// The address of a file as WinUI wants it, such as file:///C:/a%20b.png. Unlike UrlCreateFromPath, it has no
// limit for the length.
[[nodiscard]] std::wstring FileAddress(std::wstring_view path);

} // namespace skerry
