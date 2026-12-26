#include "PathMap.h"

namespace skerry
{

bool IsInside(std::wstring_view path, std::wstring_view folder)
{
    if (!slipway::IsSamePath(path.substr(0, folder.size()), folder))
    {
        return false;
    }
    // C:\Musical does not lie in C:\Music. A drive already ends with a backslash.
    return path.size() == folder.size() || folder.ends_with(L'\\') || path[folder.size()] == L'\\';
}

} // namespace skerry
