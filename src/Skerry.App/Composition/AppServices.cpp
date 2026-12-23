#include "pch.h"
#include "Composition/AppServices.h"

#include "Platform/KnownFolders.h"

namespace skerry
{

AppServices::AppServices()
    : platform{PlatformCapabilities::Detect()}, logger{LogDirectory()}, errors{logger},
      thumbnails{[this] { errors.ReportCurrentException(L"Vorschaubild"); }},
      shellThread{[this] { errors.ReportCurrentException(L"Windows-Shell"); }}, fileLauncher{shellThread},
      quickAccess{shellThread}, clipboard{shellThread},
      operationThread{[this] { errors.ReportCurrentException(L"Dateioperation"); }},
      fileOperations{operationThread, WindowsDialogs::Show},
      menuThread{[this] { errors.ReportCurrentException(L"Windows-Menü"); }}, classicMenu{menuThread},
      settings{SettingsStore{SettingsFile()}, errors}, themes{settings}, viewOptions{settings},
      scrolling{settings, errors}, menuOptions{settings},
      updateThread{[this] { errors.ReportCurrentException(L"Update"); }},
      updateService{updateThread, fileOperations, UpdateDirectory()}, updates{updateService, errors}
{
}

} // namespace skerry
