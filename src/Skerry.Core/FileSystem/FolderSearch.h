#pragma once

#include <functional>

#include "FileSystem/DirectoryReader.h"

namespace skerry
{

// Finds entries by their names in everything below a folder. Leaves out what is hidden, and does not follow
// links to other places, because they can lead in a circle.
class FolderSearch
{
public:
    explicit FolderSearch(const DirectoryReader& reader);

    struct Summary
    {
        // Not readable, or in the cloud only: Listing those would download something.
        size_t skippedFolders{};
        // There may be more than what was reported.
        bool isLimitReached{};
    };
    // Each entry has its location. Never empty.
    using Found = std::function<void(std::vector<FileItem> items)>;

    // Nobody looks through more than that, and the view stays fast.
    static constexpr size_t Limit = 2000;

    // Blocks, for large folders even for minutes. Never call it on the UI thread. Reports several times in
    // between, nearer folders first, but not the entries of folder itself.
    // Returns nothing if the caller requested to stop.
    [[nodiscard]] std::optional<Summary> Run(const slipway::FolderPath& folder, const std::wstring& query,
                                             std::stop_token stop, const Found& found) const;

private:
    DirectoryReader m_reader;
};

} // namespace skerry
