#pragma once

#include <cstdint>
#include <string>

namespace skerry
{

// One entry of a folder, as reported by the folder itself. Creating it never opens the file.
struct FileItem
{
    std::wstring name;
    bool isFolder{};
    bool isHidden{};
    // False for cloud files that exist only as a placeholder. Reading their content would download them.
    bool isContentLocal{true};
    // 0 for folders.
    uint64_t size{};
    // FILETIME: 100 ns steps since 1601, UTC.
    uint64_t modified{};

    [[nodiscard]] bool operator==(const FileItem&) const = default;
};

} // namespace skerry
