#pragma once

#include "Composition/ErrorReporter.h"
#include "Platform/Logger.h"
#include "Platform/PlatformCapabilities.h"

namespace skerry
{

// Creates all long-lived services once at startup, in the order of their dependencies.
// Classes receive only the services they need, not this object.
struct AppServices
{
    AppServices();

    PlatformCapabilities platform;
    Logger logger;
    ErrorReporter errors;
};

} // namespace skerry
