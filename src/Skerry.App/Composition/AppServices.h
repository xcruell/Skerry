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

// Creates all long-lived services at startup, in the order of their dependencies.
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
    // A separate thread, because copying may take long. Closing Skerry waits for it.
    ShellThread operationThread;
    FileOperationService fileOperations;
    // Blocked as long as a menu is open.
    ShellThread menuThread;
    ShellContextMenu classicMenu;
    IconProvider icons;
    UserSettings settings;
    ThemeService themes;
    ViewOptions viewOptions;
    WheelScrolling scrolling;
    MenuOptions menuOptions;
    // Blocked during a download.
    ShellThread updateThread;
    UpdateService updateService;
    UpdateViewModel updates;
};

} // namespace skerry
