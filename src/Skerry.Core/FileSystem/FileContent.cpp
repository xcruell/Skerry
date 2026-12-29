#include "FileSystem/FileContent.h"

#include <algorithm>
#include <vector>

#include <Windows.h>
#include <wil/resource.h>

#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/Sha256.h"

namespace skerry
{

slipway::Result<std::optional<std::wstring>> ChecksumOf(const std::wstring& path, uint64_t limit,
                                                        const std::stop_token& stop,
                                                        const std::function<void(uint64_t bytes)>& wasRead)
{
    constexpr uint64_t PartSize = 1024 * 1024;
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    if (!file)
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    slipway::Sha256 checksum;
    std::vector<char> part(static_cast<size_t>(std::min(limit, PartSize)));
    uint64_t rest = limit;
    while (rest > 0)
    {
        if (stop.stop_requested())
        {
            return std::optional<std::wstring>{};
        }
        DWORD read = 0;
        const auto wanted = static_cast<DWORD>(std::min<uint64_t>(rest, part.size()));
        if (!ReadFile(file.get(), part.data(), wanted, &read, nullptr))
        {
            return slipway::FileError::FromWin32(GetLastError(), path);
        }
        if (read == 0)
        {
            break;
        }
        checksum.Add({part.data(), read});
        rest -= read;
        wasRead(read);
    }
    return std::optional{checksum.Finish()};
}

} // namespace skerry
