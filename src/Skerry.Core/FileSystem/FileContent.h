#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>

#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// A checksum of the first bytes of a file, or of all of them if limit is larger. Blocks, and downloads cloud
// files: Call it only for files with local content. wasRead tells after every part how large it was. Empty if
// the caller requested to stop.
[[nodiscard]] slipway::Result<std::optional<std::wstring>> ChecksumOf(
    const std::wstring& path, uint64_t limit, const std::stop_token& stop,
    const std::function<void(uint64_t bytes)>& wasRead);

inline constexpr uint64_t WholeFile = UINT64_MAX;

} // namespace skerry
