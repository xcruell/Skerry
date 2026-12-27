#pragma once

#include <string>
#include <vector>

#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Operations/OperationControl.h"

namespace skerry
{

struct PackedArchive
{
    bool wasCancelled{};
    std::optional<slipway::FileError> error;
    // Folders that are only links to other places. They could lead in circles, so they are not packed.
    size_t skippedLinks{};
};

// Packs files and whole folders into the new file archive. After an error or if the user cancels, an
// incomplete file may remain. Blocks.
[[nodiscard]] PackedArchive PackZip(const std::vector<std::wstring>& paths, const std::wstring& archive,
                                    const slipway::OperationControl& control);

} // namespace skerry
