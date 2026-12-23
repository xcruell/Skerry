#include "pch.h"
#include "Composition/AppServices.h"

#include "Platform/KnownFolders.h"

namespace skerry
{

AppServices::AppServices()
    : platform{PlatformCapabilities::Detect()}, logger{LogDirectory()}, errors{logger},
      thumbnails{[this] { errors.ReportCurrentException(L"Vorschaubild"); }},
      shellThread{[this] { errors.ReportCurrentException(L"Windows-Shell"); }}, fileLauncher{shellThread}
{
}

} // namespace skerry
