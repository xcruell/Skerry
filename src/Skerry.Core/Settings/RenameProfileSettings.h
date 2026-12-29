#pragma once

#include <vector>

#include "Domain/BatchNames.h"
#include "Slipway.Core/Platform/Json.h"

namespace skerry
{

// The profiles for bulk renaming in the settings file.
[[nodiscard]] std::vector<RenameProfile> ReadRenameProfiles(ABI::Windows::Data::Json::IJsonObject* object);
void WriteRenameProfiles(ABI::Windows::Data::Json::IJsonObject* object,
                         const std::vector<RenameProfile>& profiles);

} // namespace skerry
