#include "FolderSearch.h"

#include <chrono>
#include <deque>

#include "Slipway.Core/Domain/FileName.h"

namespace skerry
{

namespace
{

// Often enough to look immediate, without rearranging the view all the time.
constexpr std::chrono::milliseconds ReportInterval{250};

bool CanLookInto(const FileItem& item)
{
    return item.isFolder && !item.isHidden && !item.isLink;
}

} // namespace

FolderSearch::FolderSearch(const DirectoryReader& reader) : m_reader{reader} {}

std::optional<FolderSearch::Summary> FolderSearch::Run(const slipway::FolderPath& folder,
                                                       const std::wstring& query, std::stop_token stop,
                                                       const Found& found) const
{
    Summary summary;
    size_t count = 0;
    std::vector<FileItem> matches;
    auto lastReport = std::chrono::steady_clock::now();
    const auto report = [&] {
        if (!matches.empty())
        {
            found(std::exchange(matches, {}));
        }
        lastReport = std::chrono::steady_clock::now();
    };

    // Relative to folder. The empty one is folder itself.
    std::deque<std::wstring> locations{L""};
    while (!locations.empty() && !summary.isLimitReached)
    {
        const std::wstring location = std::move(locations.front());
        locations.pop_front();
        auto entries = m_reader.Read(location.empty() ? folder : folder.Child(location), stop);
        if (!entries)
        {
            return std::nullopt;
        }
        if (!entries->HasValue())
        {
            ++summary.skippedFolders;
            continue;
        }
        for (FileItem& entry : std::move(*entries).Value())
        {
            entry.location = location;
            if (CanLookInto(entry))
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
            if (location.empty() || entry.isHidden || !slipway::MatchesSearch(entry.name, query))
            {
                continue;
            }
            if (count == Limit)
            {
                summary.isLimitReached = true;
                break;
            }
            ++count;
            matches.push_back(std::move(entry));
        }
        if (std::chrono::steady_clock::now() - lastReport >= ReportInterval)
        {
            report();
        }
    }
    report();
    return summary;
}

} // namespace skerry
