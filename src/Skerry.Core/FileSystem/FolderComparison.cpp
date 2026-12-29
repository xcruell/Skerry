#include "FileSystem/FolderComparison.h"

#include <algorithm>
#include <chrono>
#include <map>

#include "Domain/PathMap.h"
#include "FileSystem/FileContent.h"

namespace skerry
{

namespace
{

// Ignores upper and lower case, like Windows.
using Entries = std::map<std::wstring, slipway::FileItem, slipway::PathLess>;

Entries ByName(std::vector<slipway::FileItem> items, bool includesHidden)
{
    Entries entries;
    for (slipway::FileItem& item : items)
    {
        if (!item.isProtected && (includesHidden || !item.isHidden))
        {
            std::wstring name = item.name;
            entries.emplace(std::move(name), std::move(item));
        }
    }
    return entries;
}

// Some drives store times only in steps of two seconds.
bool HasSameTime(const slipway::FileItem& left, const slipway::FileItem& right)
{
    constexpr uint64_t Tolerance = 20'000'000;
    return std::max(left.modified, right.modified) - std::min(left.modified, right.modified) <= Tolerance;
}

class Comparison
{
public:
    Comparison(const slipway::FolderPath& left, const slipway::FolderPath& right, bool includesHidden,
               const std::stop_token& stop, const std::function<void(size_t)>& progress)
        : m_left{left}, m_right{right}, m_includesHidden{includesHidden}, m_stop{stop}, m_progress{progress}
    {
    }

    std::optional<slipway::Result<FolderDifferences>> Run()
    {
        std::vector<std::wstring> waiting{L""};
        while (!waiting.empty())
        {
            const std::wstring location = std::move(waiting.back());
            waiting.pop_back();
            auto left = slipway::DirectoryReader{}.Read(In(m_left, location), m_stop);
            auto right = slipway::DirectoryReader{}.Read(In(m_right, location), m_stop);
            if (!left || !right)
            {
                return std::nullopt;
            }
            if (!left->HasValue() || !right->HasValue())
            {
                // Without the folders themselves, there is nothing to compare.
                if (location.empty())
                {
                    return left->HasValue() ? right->Error() : left->Error();
                }
                ++m_result.skipped;
                continue;
            }
            if (!Compare(location, ByName(std::move(*left).Value(), m_includesHidden),
                         ByName(std::move(*right).Value(), m_includesHidden), waiting))
            {
                return std::nullopt;
            }
        }
        std::ranges::sort(m_result.entries, slipway::PathLess{}, &ComparedEntry::path);
        return std::move(m_result);
    }

private:
    static slipway::FolderPath In(const slipway::FolderPath& folder, const std::wstring& location)
    {
        return location.empty() ? folder : folder.Child(location);
    }

    void Add(std::wstring path, Difference difference, const slipway::FileItem* left,
             const slipway::FileItem* right)
    {
        m_result.entries.push_back({std::move(path), difference, left ? std::optional{*left} : std::nullopt,
                                    right ? std::optional{*right} : std::nullopt});
    }

    // False if the caller requested to stop.
    bool Compare(const std::wstring& location, const Entries& left, const Entries& right,
                 std::vector<std::wstring>& waiting)
    {
        const auto pathOf = [&](const std::wstring& name) {
            return location.empty() ? name : location + L'\\' + name;
        };
        for (const auto& [name, item] : left)
        {
            Count();
            const auto other = right.find(name);
            if (other == right.end())
            {
                Add(pathOf(name), Difference::OnlyLeft, &item, nullptr);
            }
            else if (item.isFolder != other->second.isFolder)
            {
                Add(pathOf(name), Difference::Different, &item, &other->second);
            }
            else if (!item.isFolder)
            {
                if (!CompareFiles(pathOf(name), item, other->second))
                {
                    return false;
                }
            }
            else if (!item.isLink && !other->second.isLink)
            {
                waiting.push_back(pathOf(name));
            }
        }
        for (const auto& [name, item] : right)
        {
            if (!left.contains(name))
            {
                Count();
                Add(pathOf(name), Difference::OnlyRight, nullptr, &item);
            }
        }
        return true;
    }

    bool CompareFiles(const std::wstring& path, const slipway::FileItem& left, const slipway::FileItem& right)
    {
        const bool hasSameTime = HasSameTime(left, right);
        bool isSame = left.size == right.size;
        if (isSame && !hasSameTime)
        {
            const auto isSameContent = HasSameContent(path, left, right);
            if (!isSameContent)
            {
                return false;
            }
            isSame = *isSameContent;
        }
        if (isSame)
        {
            ++m_result.sameFiles;
            return true;
        }
        Add(path,
            hasSameTime                      ? Difference::Different
            : left.modified > right.modified ? Difference::LeftNewer
                                             : Difference::RightNewer,
            &left, &right);
        return true;
    }

    // Nothing if the caller requested to stop.
    std::optional<bool> HasSameContent(const std::wstring& path, const slipway::FileItem& left,
                                       const slipway::FileItem& right)
    {
        if (!left.isContentLocal || !right.isContentLocal)
        {
            ++m_result.skipped;
            return false;
        }
        const auto checksumIn = [&](const slipway::FolderPath& folder) {
            return ChecksumOf(folder.PathOf(path), WholeFile, m_stop, [](uint64_t) {});
        };
        const auto first = checksumIn(m_left);
        const auto second = checksumIn(m_right);
        if (!first.HasValue() || !second.HasValue())
        {
            ++m_result.skipped;
            return false;
        }
        return first.Value() && second.Value() ? std::optional{first.Value() == second.Value()}
                                               : std::nullopt;
    }

    void Count()
    {
        constexpr std::chrono::milliseconds Interval{200};
        ++m_count;
        if (const auto now = std::chrono::steady_clock::now(); now - m_lastReport >= Interval)
        {
            m_lastReport = now;
            m_progress(m_count);
        }
    }

    const slipway::FolderPath& m_left;
    const slipway::FolderPath& m_right;
    const bool m_includesHidden;
    const std::stop_token& m_stop;
    const std::function<void(size_t)>& m_progress;
    FolderDifferences m_result;
    size_t m_count{};
    std::chrono::steady_clock::time_point m_lastReport{};
};

} // namespace

std::optional<slipway::Result<FolderDifferences>> CompareFolders(
    const slipway::FolderPath& left, const slipway::FolderPath& right, bool includesHidden,
    const std::stop_token& stop, const std::function<void(size_t entries)>& progress)
{
    return Comparison{left, right, includesHidden, stop, progress}.Run();
}

} // namespace skerry
