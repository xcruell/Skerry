#include "PathMap.h"

#include <Windows.h>

#include "Domain/FolderPath.h"

namespace skerry
{

bool PathLess::operator()(std::wstring_view left, std::wstring_view right) const noexcept
{
    return CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(),
                                static_cast<int>(right.size()), TRUE) == CSTR_LESS_THAN;
}

bool IsInside(std::wstring_view path, std::wstring_view folder)
{
    if (!IsSamePath(path.substr(0, folder.size()), folder))
    {
        return false;
    }
    // C:\Musical does not lie in C:\Music. A drive already ends with a backslash.
    return path.size() == folder.size() || folder.ends_with(L'\\') || path[folder.size()] == L'\\';
}

} // namespace skerry
