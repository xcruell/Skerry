#pragma once

#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/FileItem.h"
#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// What a file or folder says about itself. Times are FILETIME values in UTC.
struct EntryDetails
{
    slipway::FileItem item;
    uint64_t created{};
    uint64_t accessed{};
};

// Does not open the content.
[[nodiscard]] slipway::Result<EntryDetails> ReadDetails(const std::wstring& path);

struct ContentSize
{
    uint64_t bytes{};
    size_t files{};
    // Without the counted entries themselves.
    size_t folders{};
    // Folders whose content is missing in the numbers.
    size_t unreadable{};
};

// Adds up the entries and everything in them, but does not follow links to other folders. Calls changed from
// time to time. Returns nothing if it was stopped. Blocks.
[[nodiscard]] std::optional<ContentSize> CountContent(const std::vector<std::wstring>& paths,
                                                      std::stop_token stop,
                                                      const std::function<void(const ContentSize&)>& changed);

// The SHA-256 of the content, as lowercase hexadecimal digits. Reads the whole file, so one from the cloud
// gets downloaded. Returns nothing if it was stopped. Blocks.
[[nodiscard]] std::optional<slipway::Result<std::wstring>> CalculateChecksum(
    const std::wstring& path, std::stop_token stop, const std::function<void(double share)>& changed);

// Whether text contains the checksum, no matter how it is written.
[[nodiscard]] bool IsSameChecksum(std::wstring_view text, std::wstring_view checksum);

} // namespace skerry
