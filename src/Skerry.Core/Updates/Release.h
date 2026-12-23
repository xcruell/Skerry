#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "Domain/Result.h"
#include "Domain/VersionNumber.h"

namespace skerry
{

// A published version of Skerry.
struct Release
{
    VersionNumber version;
    // The zip file with the program folder, as package.ps1 creates it.
    std::wstring downloadUrl;
    uint64_t size{};
    // As lowercase hexadecimal digits.
    std::wstring sha256;
};

// Reads the reply of GitHub. Fails unless there is exactly the expected file with a checksum. Call only on a
// thread with COM.
[[nodiscard]] Result<Release> ParseRelease(std::string_view reply);

} // namespace skerry
