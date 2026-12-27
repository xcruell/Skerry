#pragma once

#include <string>

#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Operations/OperationControl.h"

namespace skerry
{

struct UnpackedArchive
{
    // The one new entry in the folder. Empty if nothing was created. After an error or if the user has
    // cancelled, its content is incomplete.
    std::wstring created;
    bool wasCancelled{};
    std::optional<slipway::FileError> error;
};

// Unpacks into a new entry of folder. An archive with several entries gets a folder with its own name. Never
// changes anything that exists. Blocks.
[[nodiscard]] UnpackedArchive UnpackZip(const std::wstring& archive, const std::wstring& folder,
                                        const slipway::OperationControl& control);

} // namespace skerry
