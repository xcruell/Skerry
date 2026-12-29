#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// Finds the folders in a folder, ordered by name. found runs on the UI thread, where
// this has to be called, unless stop was requested by then.
void FindSubfolders(slipway::FolderPath folder, bool includesHidden, std::stop_token stop,
                    slipway::ErrorReporter& errors,
                    std::function<void(const slipway::Result<std::vector<std::wstring>>& names)> found);

} // namespace skerry
