#include "FileSystem/DuplicateSearch.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>

#include <Windows.h>
#include <wil/resource.h>

#include "FileSystem/FileContent.h"

namespace skerry
{

namespace
{

// Most files that only have the same size already differ here.
constexpr uint64_t StartSize = 64 * 1024;

using Copies = std::vector<DuplicateGroup::Copy>;

// Runs a report at most several times per second.
class Reporting
{
public:
    explicit Reporting(const std::function<void(const DuplicateProgress&)>& report) : m_report{report} {}

    DuplicateProgress progress;

    void Tell()
    {
        constexpr std::chrono::milliseconds Interval{200};
        if (const auto now = std::chrono::steady_clock::now(); now - m_last >= Interval)
        {
            m_last = now;
            m_report(progress);
        }
    }

private:
    const std::function<void(const DuplicateProgress&)>& m_report;
    std::chrono::steady_clock::time_point m_last{};
};

// False if the caller requested to stop.
bool ReadFiles(const slipway::FolderPath& start, bool includesHidden, const std::stop_token& stop,
               Reporting& reporting, std::map<uint64_t, Copies>& bySize, size_t& skipped)
{
    std::vector<slipway::FolderPath> waiting{start};
    while (!waiting.empty())
    {
        const slipway::FolderPath folder = std::move(waiting.back());
        waiting.pop_back();
        const auto entries = slipway::DirectoryReader{}.Read(folder, stop);
        if (!entries)
        {
            return false;
        }
        if (!entries->HasValue())
        {
            ++skipped;
            continue;
        }
        for (const slipway::FileItem& entry : entries->Value())
        {
            if (entry.isProtected || entry.isLink || (entry.isHidden && !includesHidden))
            {
                continue;
            }
            if (!entry.isContentLocal)
            {
                ++skipped;
            }
            else if (entry.isFolder)
            {
                waiting.push_back(folder.Child(entry.name));
            }
            else
            {
                ++reporting.progress.files;
                if (entry.size > 0)
                {
                    bySize[entry.size].push_back({folder.PathOf(entry.name), entry.modified});
                }
            }
        }
        reporting.Tell();
    }
    return true;
}

// A file can have several names in Windows. Deleting one of them would free nothing.
void KeepOneNameEach(Copies& copies)
{
    std::set<std::pair<DWORD, uint64_t>> known;
    std::erase_if(copies, [&](const DuplicateGroup::Copy& copy) {
        const wil::unique_hfile file{CreateFileW(
            slipway::ToExtendedPath(copy.path).c_str(), FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr)};
        BY_HANDLE_FILE_INFORMATION info{};
        // Whoever cannot tell is not left out. Such a file cannot be read later either.
        return file && GetFileInformationByHandle(file.get(), &info) && info.nNumberOfLinks > 1 &&
               !known
                    .emplace(info.dwVolumeSerialNumber,
                             (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow)
                    .second;
    });
}

// Divides files by their content, or by the start of it. Nothing if the caller requested to stop.
std::optional<std::vector<Copies>> Divide(const Copies& copies, uint64_t limit, const std::stop_token& stop,
                                          Reporting& reporting, size_t& skipped)
{
    std::map<std::wstring, Copies> byContent;
    for (const DuplicateGroup::Copy& copy : copies)
    {
        const auto checksum = ChecksumOf(copy.path, limit, stop, [&](uint64_t bytes) {
            reporting.progress.comparedBytes += bytes;
            reporting.Tell();
        });
        if (!checksum.HasValue())
        {
            ++skipped;
        }
        else if (!checksum.Value())
        {
            return std::nullopt;
        }
        else
        {
            byContent[*checksum.Value()].push_back(copy);
        }
    }
    std::vector<Copies> divided;
    for (auto& [checksum, same] : byContent)
    {
        if (same.size() > 1)
        {
            divided.push_back(std::move(same));
        }
    }
    return divided;
}

} // namespace

uint64_t DuplicateGroup::Surplus() const noexcept
{
    return size * (copies.size() - 1);
}

std::optional<DuplicateResult> FindDuplicates(
    const slipway::FolderPath& folder, bool includesHidden, const std::stop_token& stop,
    const std::function<void(const DuplicateProgress& progress)>& progress)
{
    Reporting reporting{progress};
    DuplicateResult result;
    std::map<uint64_t, Copies> bySize;
    if (!ReadFiles(folder, includesHidden, stop, reporting, bySize, result.skipped))
    {
        return std::nullopt;
    }
    std::erase_if(bySize, [](auto& entry) {
        if (entry.second.size() > 1)
        {
            KeepOneNameEach(entry.second);
        }
        return entry.second.size() < 2;
    });
    for (const auto& [size, copies] : bySize)
    {
        reporting.progress.bytesToCompare += size * copies.size();
    }
    for (const auto& [size, copies] : bySize)
    {
        auto candidates = Divide(copies, StartSize, stop, reporting, result.skipped);
        if (!candidates)
        {
            return std::nullopt;
        }
        // What need not be read any more, and what is read a second time.
        uint64_t remaining = 0;
        for (const Copies& same : *candidates)
        {
            remaining += size > StartSize ? size * same.size() : 0;
        }
        reporting.progress.bytesToCompare -= size * copies.size();
        reporting.progress.bytesToCompare += std::min(size, StartSize) * copies.size() + remaining;
        for (const Copies& same : *candidates)
        {
            auto groups = size > StartSize ? Divide(same, WholeFile, stop, reporting, result.skipped)
                                           : std::optional{std::vector<Copies>{same}};
            if (!groups)
            {
                return std::nullopt;
            }
            for (Copies& group : *groups)
            {
                std::ranges::stable_sort(group, {}, &DuplicateGroup::Copy::modified);
                result.groups.push_back({size, std::move(group)});
            }
        }
    }
    std::ranges::stable_sort(result.groups, std::greater{}, &DuplicateGroup::Surplus);
    result.files = reporting.progress.files;
    return result;
}

} // namespace skerry
