#include "DropAction.h"

#include <algorithm>

#include <Windows.h>

#include "FolderPath.h"

namespace skerry
{

namespace
{

bool AreSame(std::wstring_view left, std::wstring_view right)
{
    return CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(),
                                static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
}

// Only drives such as C:\ have one.
std::wstring_view WithoutTrailingBackslash(std::wstring_view path)
{
    return path.ends_with(L'\\') ? path.substr(0, path.size() - 1) : path;
}

bool IsSameOrInside(std::wstring_view folder, std::wstring_view path)
{
    folder = WithoutTrailingBackslash(folder);
    path = WithoutTrailingBackslash(path);
    return folder.size() >= path.size() && AreSame(folder.substr(0, path.size()), path) &&
           (folder.size() == path.size() || folder[path.size()] == L'\\');
}

} // namespace

bool LiesIn(std::wstring_view path, std::wstring_view folder)
{
    const size_t end = path.rfind(L'\\');
    return end != std::wstring_view::npos && AreSame(path.substr(0, end), WithoutTrailingBackslash(folder));
}

DropAction ChooseDropAction(const std::vector<std::wstring>& paths, std::wstring_view folder,
                            bool isControlDown, bool isShiftDown)
{
    if (paths.empty() ||
        std::ranges::any_of(paths, [&](const std::wstring& path) { return IsSameOrInside(folder, path); }))
    {
        return DropAction::None;
    }
    if (isControlDown)
    {
        return DropAction::Copy;
    }
    if (std::ranges::any_of(paths, [&](const std::wstring& path) { return LiesIn(path, folder); }))
    {
        return DropAction::None;
    }
    const bool isSameDrive = std::ranges::all_of(
        paths, [&](const std::wstring& path) { return AreSame(RootOf(path), RootOf(folder)); });
    return isShiftDown || isSameDrive ? DropAction::Move : DropAction::Copy;
}

} // namespace skerry
