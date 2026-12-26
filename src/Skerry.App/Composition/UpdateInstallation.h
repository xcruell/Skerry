#pragma once

#include "Composition/AppServices.h"
#include "Updates/StartOptions.h"

namespace skerry
{

// Replaces the Skerry in options.installation with this one, starts it and calls finished on a background
// thread. This program shows no window of its own in the meantime. If something fails, the user learns it,
// and the old version starts again.
void InstallThisVersion(AppServices& services, StartOptions options, std::function<void()> finished);

} // namespace skerry
