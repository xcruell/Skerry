#pragma once

#include "Composition/ErrorReporter.h"
#include "FileSystem/DirectoryReader.h"
#include "Platform/Logger.h"
#include "Platform/PlatformCapabilities.h"
#include "Platform/ShellThread.h"
#include "Shell/FileLauncher.h"
#include "Shell/ThumbnailService.h"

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
    DirectoryReader directoryReader;
    ThumbnailService thumbnails;
    ShellThread shellThread;
    FileLauncher fileLauncher;
};

} // namespace skerry
