#include "FileSystem/SpaceTree.h"

#include <algorithm>

#include <Windows.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

template <typename Entry> bool IsLarger(const Entry& left, const Entry& right)
{
    return left.bytes > right.bytes;
}

} // namespace

SpaceTree::SpaceTree(slipway::FolderPath root) : m_root{std::move(root)}, m_nodes(1), m_open{Root}
{
    m_nodes[Root].name = m_root.Name();
}

void SpaceTree::Work(std::stop_token stop)
{
    const slipway::DirectoryReader reader;
    std::unique_lock lock{m_lock};
    // Folders that are being read may still contain more.
    const auto hasNews = [this] { return !m_open.empty() || m_reading == 0; };
    while (m_changed.wait(lock, stop, hasNews) && !stop.stop_requested() && !m_open.empty())
    {
        const size_t folder = m_open.back();
        m_open.pop_back();
        const slipway::FolderPath path = PathWithLock(folder);
        ++m_reading;
        // Also after an exception, because the other threads would wait forever.
        const auto finished = wil::scope_exit([this, &lock] {
            if (!lock.owns_lock())
            {
                lock.lock();
            }
            --m_reading;
            m_changed.notify_all();
        });
        lock.unlock();
        const auto entries = reader.ReadOccupied(path, stop);
        lock.lock();
        if (entries)
        {
            Add(folder, *entries);
        }
        else
        {
            // Stopped before the end, so this one is still missing.
            m_open.push_back(folder);
        }
    }
}

void SpaceTree::Add(size_t folder, const slipway::Result<std::vector<slipway::OccupiedEntry>>& entries)
{
    if (!entries.HasValue())
    {
        m_nodes[folder].isUnreadable = true;
        ++m_unreadable;
        return;
    }
    uint64_t bytes = 0;
    size_t files = 0;
    for (const slipway::OccupiedEntry& entry : entries.Value())
    {
        if (entry.isFolder)
        {
            const size_t child = m_nodes.size();
            m_nodes.push_back({.name = entry.name, .parent = folder});
            m_nodes[folder].children.push_back(child);
            ++m_folders;
            if (entry.canBeRead)
            {
                m_open.push_back(child);
            }
            continue;
        }
        ++files;
        bytes += entry.bytes;
        Node& node = m_nodes[folder];
        if (entry.bytes < SmallFile)
        {
            ++node.smallFiles;
            node.smallBytes += entry.bytes;
        }
        else
        {
            node.largeFiles.push_back({folder, entry.name, entry.bytes});
            Remember(node.largeFiles.back());
        }
    }
    for (size_t place = folder;; place = m_nodes[place].parent)
    {
        m_nodes[place].bytes += bytes;
        m_nodes[place].files += files;
        if (place == Root)
        {
            break;
        }
    }
}

void SpaceTree::Remember(const File& file)
{
    if (m_largest.size() == MostLargestFiles)
    {
        if (file.bytes <= m_largest.front().bytes)
        {
            return;
        }
        std::ranges::pop_heap(m_largest, IsLarger<File>);
        m_largest.pop_back();
    }
    m_largest.push_back(file);
    std::ranges::push_heap(m_largest, IsLarger<File>);
}

bool SpaceTree::Forget(const std::wstring& path)
{
    const std::scoped_lock lock{m_lock};
    WI_ASSERT(m_open.empty() && m_reading == 0);
    if (!slipway::IsInside(path, m_root.Text()))
    {
        return false;
    }
    std::wstring_view rest = std::wstring_view{path}.substr(m_root.Text().size());
    size_t folder = Root;
    while (true)
    {
        // A drive ends with a backslash, other folders do not.
        rest.remove_prefix(std::min(rest.find_first_not_of(L'\\'), rest.size()));
        const size_t end = rest.find(L'\\');
        const std::wstring_view name = rest.substr(0, end);
        const auto child = FindChild(folder, name);
        if (end == std::wstring_view::npos)
        {
            Node& node = m_nodes[folder];
            const auto file = std::ranges::find_if(
                node.largeFiles, [&](const File& known) { return slipway::IsSamePath(known.name, name); });
            if (child)
            {
                Subtract(folder, m_nodes[*child].bytes, m_nodes[*child].files);
                std::erase(node.children, *child);
            }
            else if (file != node.largeFiles.end())
            {
                Subtract(folder, file->bytes, 1);
                node.largeFiles.erase(file);
            }
            else
            {
                return false;
            }
            CountAgain();
            return true;
        }
        if (!child)
        {
            return false;
        }
        folder = *child;
        rest.remove_prefix(end);
    }
}

std::optional<size_t> SpaceTree::FindChild(size_t folder, std::wstring_view name) const
{
    const auto& children = m_nodes[folder].children;
    const auto child = std::ranges::find_if(
        children, [&](size_t place) { return slipway::IsSamePath(m_nodes[place].name, name); });
    return child == children.end() ? std::nullopt : std::optional{*child};
}

void SpaceTree::Subtract(size_t folder, uint64_t bytes, size_t files)
{
    for (size_t place = folder;; place = m_nodes[place].parent)
    {
        m_nodes[place].bytes -= bytes;
        m_nodes[place].files -= files;
        if (place == Root)
        {
            break;
        }
    }
}

void SpaceTree::CountAgain()
{
    m_largest.clear();
    m_folders = 0;
    m_unreadable = 0;
    std::vector<size_t> waiting{Root};
    while (!waiting.empty())
    {
        const Node& node = m_nodes[waiting.back()];
        waiting.pop_back();
        m_folders += node.children.size();
        m_unreadable += node.isUnreadable ? 1 : 0;
        std::ranges::for_each(node.largeFiles, [this](const File& file) { Remember(file); });
        waiting.insert(waiting.end(), node.children.begin(), node.children.end());
    }
}

SpaceTree::Totals SpaceTree::Sum() const
{
    const std::scoped_lock lock{m_lock};
    return {m_nodes[Root].bytes, m_nodes[Root].files, m_folders, m_unreadable,
            m_open.empty() && m_reading == 0};
}

SpaceTree::Folder SpaceTree::Describe(size_t folder) const
{
    const Node& node = m_nodes[folder];
    return {folder,
            node.name,
            node.bytes,
            node.files,
            node.isUnreadable,
            !node.children.empty() || !node.largeFiles.empty() || node.smallFiles > 0};
}

SpaceTree::Folder SpaceTree::Find(size_t folder) const
{
    const std::scoped_lock lock{m_lock};
    return Describe(folder);
}

SpaceTree::FolderContent SpaceTree::Content(size_t folder) const
{
    FolderContent content;
    {
        const std::scoped_lock lock{m_lock};
        const Node& node = m_nodes[folder];
        content.folders.reserve(node.children.size());
        for (const size_t child : node.children)
        {
            content.folders.push_back(Describe(child));
        }
        content.files = node.largeFiles;
        content.smallFiles = node.smallFiles;
        content.smallBytes = node.smallBytes;
    }
    std::ranges::stable_sort(content.folders, IsLarger<Folder>);
    std::ranges::stable_sort(content.files, IsLarger<File>);
    return content;
}

std::vector<SpaceTree::File> SpaceTree::LargestFiles() const
{
    std::vector<File> files;
    {
        const std::scoped_lock lock{m_lock};
        files = m_largest;
    }
    std::ranges::stable_sort(files, IsLarger<File>);
    return files;
}

slipway::FolderPath SpaceTree::PathOf(size_t folder) const
{
    const std::scoped_lock lock{m_lock};
    return PathWithLock(folder);
}

slipway::FolderPath SpaceTree::PathWithLock(size_t folder) const
{
    std::vector<size_t> way;
    for (; folder != Root; folder = m_nodes[folder].parent)
    {
        way.push_back(folder);
    }
    slipway::FolderPath path = m_root;
    for (; !way.empty(); way.pop_back())
    {
        path = path.Child(m_nodes[way.back()].name);
    }
    return path;
}

} // namespace skerry
