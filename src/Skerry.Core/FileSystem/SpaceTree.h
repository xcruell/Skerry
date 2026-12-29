#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

// How much space a folder and everything in it takes on its drive. It grows while several threads measure,
// and can be read at any time. Links to other folders are not followed. All functions can be called on any
// thread.
class SpaceTree
{
public:
    // The measured folder itself.
    static constexpr size_t Root = 0;
    // Smaller files are only counted, because a drive easily has a million of them.
    static constexpr uint64_t SmallFile = uint64_t{64} * 1024;
    static constexpr size_t MostLargestFiles = 200;

    explicit SpaceTree(slipway::FolderPath root);

    // Measures until everything is done or stop is requested. Call it on as many threads as should help.
    void Work(std::stop_token stop);

    struct Totals
    {
        uint64_t bytes{};
        size_t files{};
        // Without the measured one.
        size_t folders{};
        // Their content is missing in the numbers.
        size_t unreadable{};
        bool isComplete{};
    };
    struct Folder
    {
        size_t id{};
        std::wstring name;
        // With everything in it.
        uint64_t bytes{};
        size_t files{};
        bool isUnreadable{};
        // Whether there is anything that Content could return.
        bool hasContent{};
    };
    struct File
    {
        // The folder that contains it.
        size_t folder{};
        std::wstring name;
        uint64_t bytes{};
    };
    struct FolderContent
    {
        // Both have the largest ones first.
        std::vector<Folder> folders;
        std::vector<File> files;
        size_t smallFiles{};
        uint64_t smallBytes{};
    };

    [[nodiscard]] Totals Sum() const;
    [[nodiscard]] Folder Find(size_t folder) const;
    [[nodiscard]] FolderContent Content(size_t folder) const;
    // Of all folders together, the largest first.
    [[nodiscard]] std::vector<File> LargestFiles() const;
    [[nodiscard]] slipway::FolderPath PathOf(size_t folder) const;

    // Leaves out a file or folder that does not exist any more. Only once everything is measured. Returns
    // false if the path is unknown. Small files are, because nobody has noted their names.
    bool Forget(const std::wstring& path);

private:
    struct Node
    {
        std::wstring name;
        size_t parent{};
        uint64_t bytes{};
        size_t files{};
        bool isUnreadable{};
        std::vector<size_t> children;
        std::vector<File> largeFiles;
        size_t smallFiles{};
        uint64_t smallBytes{};
    };

    // All of these need the lock.
    [[nodiscard]] slipway::FolderPath PathWithLock(size_t folder) const;
    [[nodiscard]] Folder Describe(size_t folder) const;
    void Add(size_t folder, const slipway::Result<std::vector<slipway::OccupiedEntry>>& entries);
    void Remember(const File& file);
    // The child of a folder with this name.
    [[nodiscard]] std::optional<size_t> FindChild(size_t folder, std::wstring_view name) const;
    void Subtract(size_t folder, uint64_t bytes, size_t files);
    // Everything that is not a sum of its own folder.
    void CountAgain();

    slipway::FolderPath m_root;
    mutable std::mutex m_lock;
    std::condition_variable_any m_changed;
    std::vector<Node> m_nodes;
    // Folders that nobody has read yet.
    std::vector<size_t> m_open;
    // Threads that are reading a folder.
    size_t m_reading{};
    size_t m_unreadable{};
    // Without the measured one, and without those that are forgotten.
    size_t m_folders{};
    // A heap with the smallest one in front.
    std::vector<File> m_largest;
};

} // namespace skerry
