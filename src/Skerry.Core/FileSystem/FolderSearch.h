#pragma once

#include <functional>

#include "Slipway.Core/FileSystem/DirectoryReader.h"

namespace skerry
{

// Finds entries by their names in everything below a folder, and files by the text in them. Does not follow
// links to other places, because they can lead in a circle.
class FolderSearch
{
public:
    explicit FolderSearch(const slipway::DirectoryReader& reader);

    struct Scope
    {
        bool includesSubfolders{};
        // Of text files, also of those in the folder itself.
        bool includesContents{};

        [[nodiscard]] bool operator==(const Scope&) const = default;
    };
    struct Summary
    {
        // Not readable, or in the cloud only: Listing those would download something.
        size_t skippedFolders{};
        // Whose text could not be searched, for the same reasons.
        size_t skippedFiles{};
        // There may be more than what was reported.
        bool isLimitReached{};
    };
    // Each entry has its location, unless it lies in the folder itself. Never empty.
    using Found = std::function<void(std::vector<slipway::FileItem> items)>;

    // Nobody looks through more than that, and the view stays fast.
    static constexpr size_t Limit = 2000;

    // Blocks, for large folders even for minutes. Never call it on the UI thread. Reports several times in
    // between, nearer folders first. Leaves out entries of folder itself that match by their names, because
    // the caller knows them.
    // Returns nothing if the caller requested to stop.
    [[nodiscard]] std::optional<Summary> Run(const slipway::FolderPath& folder, const std::wstring& query,
                                             Scope scope, bool includesHidden, std::stop_token stop,
                                             const Found& found) const;

private:
    slipway::DirectoryReader m_reader;
};

} // namespace skerry
