#include "DropAction.h"

#include <algorithm>

#include <Windows.h>

#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

namespace
{

// Only drives such as C:\ have one.
std::wstring_view WithoutTrailingBackslash(std::wstring_view path)
{
    return path.ends_with(L'\\') ? path.substr(0, path.size() - 1) : path;
}

bool IsSameOrInside(std::wstring_view folder, std::wstring_view path)
{
    folder = WithoutTrailingBackslash(folder);
    path = WithoutTrailingBackslash(path);
    return folder.size() >= path.size() && slipway::IsSamePath(folder.substr(0, path.size()), path) &&
           (folder.size() == path.size() || folder[path.size()] == L'\\');
}

} // namespace

bool LiesIn(std::wstring_view path, std::wstring_view folder)
{
    const size_t end = path.rfind(L'\\');
    return end != std::wstring_view::npos &&
           slipway::IsSamePath(path.substr(0, end), WithoutTrailingBackslash(folder));
}

DropAction ChooseDropAction(const std::vector<std::wstring>& paths, std::wstring_view folder,
                            bool isControlDown, bool isShiftDown, DropHabit habit)
{
    if (paths.empty() || slipway::IsServer(folder) ||
        std::ranges::any_of(paths, [&](const std::wstring& path) { return IsSameOrInside(folder, path); }))
    {
        return DropAction::None;
    }
    // A whole drive or share can only be copied.
    if (isControlDown || std::ranges::any_of(paths, slipway::IsRoot))
    {
        return DropAction::Copy;
    }
    if (std::ranges::any_of(paths, [&](const std::wstring& path) { return LiesIn(path, folder); }))
    {
        return DropAction::None;
    }
    if (habit != DropHabit::LikeExplorer)
    {
        return (habit == DropHabit::Move) != isShiftDown ? DropAction::Move : DropAction::Copy;
    }
    const bool isSameDrive = std::ranges::all_of(paths, [&](const std::wstring& path) {
        return slipway::IsSamePath(slipway::RootOf(path), slipway::RootOf(folder));
    });
    return isShiftDown || isSameDrive ? DropAction::Move : DropAction::Copy;
}

} // namespace skerry
