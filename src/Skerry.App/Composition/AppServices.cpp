#include "pch.h"
#include "Composition/AppServices.h"

#include "Platform/KnownFolders.h"

namespace skerry
{

AppServices::AppServices() : platform{PlatformCapabilities::Detect()}, logger{LogDirectory()}, errors{logger}
{
}

} // namespace skerry
