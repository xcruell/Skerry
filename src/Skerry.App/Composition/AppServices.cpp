#include "pch.h"
#include "Composition/AppServices.h"

#include "Composition/ProgramLanguage.h"
#include "Platform/KnownFolders.h"

namespace skerry
{

AppServices::AppServices()
    : platform{PlatformCapabilities::Detect()}, logger{LogDirectory()}, errors{logger},
      thumbnails{[this] { errors.ReportCurrentException(L"Preview"); }},
      shellThread{[this] { errors.ReportCurrentException(L"Windows shell"); }}, fileLauncher{shellThread},
      quickAccess{shellThread}, wallpaper{shellThread}, clipboard{shellThread},
      operationThread{[this] { errors.ReportCurrentException(L"File operation"); }},
      fileOperations{operationThread, WindowsDialogs::Show},
      menuThread{[this] { errors.ReportCurrentException(L"Windows menu"); }}, classicMenu{menuThread},
      iconStore{IconDirectory()}, icons{iconStore, errors}, fileChooser{menuThread},
      explorerShortcut{StartedProgram()}, dialogs{errors},
      internetThread{[this] { errors.ReportCurrentException(L"Internet"); }},
      websites{internetThread, iconStore}, settings{SettingsStore{SettingsFile()}, errors},
      themes{settings, errors}, background{winrt::make_self<BackgroundImage>(settings, errors)},
      viewOptions{settings}, arrangements{settings}, looks{settings, icons},
      previews{thumbnails, looks, icons, errors}, scrolling{settings, errors}, sections{settings, errors},
      menuOptions{settings}, parts{settings},
      updateService{internetThread, fileOperations, UpdateDirectory()}, updates{updateService, errors}
{
    ApplyLanguage(settings.Current().language);
}

} // namespace skerry
