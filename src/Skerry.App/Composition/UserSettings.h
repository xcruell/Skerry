#pragma once

#include "Settings/SettingsStore.h"
#include "Slipway/Composition/UserSettings.h"

namespace skerry
{

// The settings while Skerry is running, shared by everything that has some.
using UserSettings = slipway::StoredSettings<SettingsStore, Settings>;

} // namespace skerry
