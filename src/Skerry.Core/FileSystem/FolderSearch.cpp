#include "FileSystem/FolderSearch.h"

#include <chrono>
#include <deque>

#include "FileSystem/TextFile.h"
#include "Slipway.Core/Domain/FileName.h"

namespace skerry
{

namespace
{

// Often enough to look immediate, without rearranging the view all the time.
constexpr std::chrono::milliseconds ReportInterval{250};

std::wstring WithoutOuterSpaces(const std::wstring& query)
{
    const size_t start = query.find_first_not_of(L' ');
    return start == std::wstring::npos ? std::wstring{}
                                       : query.substr(start, query.find_last_not_of(L' ') + 1 - start);
}

// Counts the file as skipped if nobody can tell.
bool HasText(const std::wstring& path, const slipway::FileItem& file, const std::wstring& phrase,
             const std::stop_token& stop, FolderSearch::Summary& summary)
{
    if (file.isFolder || phrase.empty())
    {
        return false;
    }
    if (!file.isContentLocal)
    {
        ++summary.skippedFiles;
        return false;
    }
    const auto result = ContainsText(path, phrase, stop);
    if (!result.HasValue())
    {
        ++summary.skippedFiles;
        return false;
    }
    return result.Value();
}

} // namespace

FolderSearch::FolderSearch(const slipway::DirectoryReader& reader) : m_reader{reader} {}

std::optional<FolderSearch::Summary> FolderSearch::Run(const slipway::FolderPath& folder,
                                                       const std::wstring& query, Scope scope,
                                                       bool includesHidden, std::stop_token stop,
                                                       const Found& found) const
{
    const std::wstring phrase = scope.includesContents ? WithoutOuterSpaces(query) : std::wstring{};
    Summary summary;
    size_t count = 0;
    std::vector<slipway::FileItem> collected;
    auto lastReport = std::chrono::steady_clock::now();
    const auto report = [&] {
        if (!collected.empty())
        {
            found(std::exchange(collected, {}));
        }
        lastReport = std::chrono::steady_clock::now();
    };

    // Relative to folder. The empty one is folder itself.
    std::deque<std::wstring> locations{L""};
    while (!locations.empty() && !summary.isLimitReached)
    {
        const std::wstring location = std::move(locations.front());
        locations.pop_front();
        const slipway::FolderPath current = location.empty() ? folder : folder.Child(location);
        auto entries = m_reader.Read(current, stop);
        if (!entries)
        {
            return std::nullopt;
        }
        if (!entries->HasValue())
        {
            ++summary.skippedFolders;
            continue;
        }
        for (slipway::FileItem& entry : std::move(*entries).Value())
        {
            if (stop.stop_requested())
            {
                return std::nullopt;
            }
            if (entry.isProtected || (entry.isHidden && !includesHidden))
            {
                continue;
            }
            entry.location = location;
            if (scope.includesSubfolders && entry.isFolder && !entry.isLink)
            {
                if (entry.isContentLocal)
                {
                    locations.push_back(entry.RelativePath());
                }
                else
                {
                    ++summary.skippedFolders;
                }
            }
            const bool matches = slipway::MatchesSearch(entry.name, query)
                                     ? !location.empty()
                                     : HasText(current.PathOf(entry.name), entry, phrase, stop, summary);
            // Reading the texts of a single folder can take long.
            if (std::chrono::steady_clock::now() - lastReport >= ReportInterval)
            {
                report();
            }
            if (!matches)
            {
                continue;
            }
            if (count == Limit)
            {
                summary.isLimitReached = true;
                break;
            }
            ++count;
            collected.push_back(std::move(entry));
        }
    }
    report();
    return summary;
}

} // namespace skerry
