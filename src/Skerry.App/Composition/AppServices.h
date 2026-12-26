#pragma once

#include "Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Controls/CollapsibleSections.h"
#include "Controls/Dialog.h"
#include "Controls/WheelScrolling.h"
#include "FileSystem/DirectoryReader.h"
#include "Operations/FileOperationService.h"
#include "Platform/Logger.h"
#include "Platform/PlatformCapabilities.h"
#include "Platform/ShellThread.h"
#include "Shell/DesktopWallpaper.h"
#include "Shell/ExplorerShortcut.h"
#include "Shell/FileChooser.h"
#include "Shell/FileClipboard.h"
#include "Shell/FileLauncher.h"
#include "Shell/ForeignMenu.h"
#include "Shell/IconStore.h"
#include "Shell/QuickAccessService.h"
#include "Shell/ShellContextMenu.h"
#include "Shell/ThumbnailService.h"
#include "Themes/IconProvider.h"
#include "Themes/BackgroundImage.h"
#include "Themes/ThemeService.h"
#include "Updates/UpdateService.h"
#include "ViewModels/FileOperationsViewModel.h"
#include "ViewModels/FolderArrangements.h"
#include "ViewModels/FilePreview.h"
#include "ViewModels/FolderLooks.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/WindowParts.h"
#include "ViewModels/UpdateViewModel.h"
#include "ViewModels/ViewOptions.h"
#include "Views/ContextMenu.h"
#include "Websites/WebsiteDetails.h"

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
    DesktopWallpaper wallpaper;
    FileClipboard clipboard;
    // A separate thread, because copying may take long. Closing Skerry waits for it.
    ShellThread operationThread;
    FileOperationService fileOperations;
    // Blocked as long as a menu or the choice of a file is open.
    ShellThread menuThread;
    ShellContextMenu classicMenu;
    // Shared by all tabs.
    std::shared_ptr<UndoHistory> undo{std::make_shared<UndoHistory>()};
    // Waits for the menu host.
    ShellThread foreignMenuThread;
    ForeignMenu foreignMenu;
    IconStore iconStore;
    IconProvider icons;
    FileChooser fileChooser;
    ExplorerShortcut explorerShortcut;
    DialogQueue dialogs;
    // Blocked during a download.
    ShellThread internetThread;
    WebsiteDetails websites;
    UserSettings settings;
    ThemeService themes;
    winrt::com_ptr<BackgroundImage> background;
    ViewOptions viewOptions;
    FolderArrangements arrangements;
    FolderLooks looks;
    FilePreview previews;
    WheelScrolling scrolling;
    CollapsibleSections sections;
    MenuOptions menuOptions;
    ContextMenu contextMenu;
    WindowParts parts;
    UpdateService updateService;
    UpdateViewModel updates;
};

} // namespace skerry
