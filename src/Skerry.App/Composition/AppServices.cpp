#include "pch.h"
#include "Composition/AppServices.h"

#include "Slipway/Composition/ProgramLanguage.h"
#include "Platform/KnownFolders.h"
#include "Platform/ProgramLayout.h"
#include "ProgramVersion.h"

namespace skerry
{

AppServices::AppServices()
    : platform{slipway::PlatformCapabilities::Detect()}, logger{slipway::LogDirectory(Identity), Identity},
      errors{logger, Identity}, thumbnails{[this] { errors.ReportCurrentException(L"Preview"); }},
      shellThread{[this] { errors.ReportCurrentException(L"Windows shell"); }}, fileLauncher{shellThread},
      quickAccess{shellThread}, wallpaper{shellThread}, clipboard{shellThread},
      operationThread{[this] { errors.ReportCurrentException(L"File operation"); }},
      fileOperations{operationThread, slipway::WindowsDialogs::Show},
      archives{operationThread, fileOperations},
      menuThread{[this] { errors.ReportCurrentException(L"Windows menu"); }}, classicMenu{menuThread},
      foreignMenuThread{[this] { errors.ReportCurrentException(L"Menu of other programs"); }},
      foreignMenu{foreignMenuThread, slipway::ProgramDirectory() / MenuHostName, logger},
      iconStore{IconDirectory()}, icons{iconStore, errors}, fileChooser{menuThread},
      explorerShortcut{slipway::StartedProgram(Identity)}, dialogs{errors}, notices{errors},
      operations{notices, dialogs, errors},
      propertiesThread{[this] { errors.ReportCurrentException(L"Properties"); }},
      properties{propertiesThread, errors},
      internetThread{[this] { errors.ReportCurrentException(L"Internet"); }},
      websites{internetThread, iconStore},
      settings{SettingsStore{slipway::SettingsFilePath(Identity)}, errors}, shortcuts{settings},
      languageChange{settings, errors}, themes{settings, errors},
      background{winrt::make_self<slipway::BackgroundImage>(settings, errors)}, viewOptions{settings},
      arrangements{settings}, looks{settings, icons}, previews{thumbnails, icons, errors},
      scrolling{settings, errors}, sections{settings, errors}, menuOptions{settings},
      contextMenu{menuOptions, shellThread, icons, errors}, parts{settings},
      updateService{Identity, internetThread, fileOperations, slipway::UpdateDirectory(Identity)},
      updates{Identity, slipway::VersionNumber::Parse(L"" SKERRY_VERSION_TEXT).value(), updateService, errors}
{
    slipway::ApplyLanguage(settings.Current().shared.language);
}

} // namespace skerry
