#include "pch.h"
#include "ViewModels/Subfolders.h"

#include "Slipway.Core/Domain/SortOrder.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway/Composition/BackgroundWork.h"

namespace skerry
{

namespace
{

std::optional<slipway::Result<std::vector<std::wstring>>> ReadNames(const slipway::FolderPath& folder,
                                                                    bool includesHidden,
                                                                    const std::stop_token& stop)
{
    auto items = slipway::DirectoryReader{}.Read(folder, stop);
    if (!items)
    {
        return std::nullopt;
    }
    if (!items->HasValue())
    {
        return items->Error();
    }
    std::vector<slipway::FileItem> folders = std::move(*items).Value();
    std::erase_if(folders, [&](const slipway::FileItem& item) {
        return !item.isFolder || item.isProtected || (item.isHidden && !includesHidden);
    });
    Sort(folders, {});
    std::vector<std::wstring> names;
    names.reserve(folders.size());
    std::ranges::transform(folders, std::back_inserter(names), &slipway::FileItem::name);
    return names;
}

} // namespace

void FindSubfolders(slipway::FolderPath folder, bool includesHidden, std::stop_token stop,
                    slipway::ErrorReporter& errors,
                    std::function<void(const slipway::Result<std::vector<std::wstring>>& names)> found)
{
    slipway::RunInBackground(
        errors, L"Subfolders", stop,
        [folder = std::move(folder), includesHidden, stop] {
            return ReadNames(folder, includesHidden, stop);
        },
        [found = std::move(found)](const auto& names) {
            // Empty only after a stop request, and those never get here.
            found(names.value());
        });
}

} // namespace skerry
