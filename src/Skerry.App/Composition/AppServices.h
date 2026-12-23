#pragma once

#include "Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Controls/WheelScrolling.h"
#include "FileSystem/DirectoryReader.h"
#include "Operations/FileOperationService.h"
#include "Platform/Logger.h"
#include "Platform/PlatformCapabilities.h"
#include "Platform/ShellThread.h"
#include "Shell/FileClipboard.h"
#include "Shell/FileLauncher.h"
#include "Shell/QuickAccessService.h"
#include "Shell/ShellContextMenu.h"
#include "Shell/ThumbnailService.h"
#include "Themes/IconProvider.h"
#include "Themes/ThemeService.h"
#include "Updates/UpdateService.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/UpdateViewModel.h"
#include "ViewModels/ViewOptions.h"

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
    QuickAccessService quickAccess;
    FileClipboard clipboard;
    // Of its own, because copying may take long. Closing Skerry waits until it is done.
    ShellThread operationThread;
    FileOperationService fileOperations;
    // Also of its own. It is busy as long as a menu is open.
    ShellThread menuThread;
    ShellContextMenu classicMenu;
    IconProvider icons;
    UserSettings settings;
    ThemeService themes;
    ViewOptions viewOptions;
    WheelScrolling scrolling;
    MenuOptions menuOptions;
    // Of its own, because a download may take long.
    ShellThread updateThread;
    UpdateService updateService;
    UpdateViewModel updates;
};

} // namespace skerry
