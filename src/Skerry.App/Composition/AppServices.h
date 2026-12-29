#pragma once

#include "Slipway/Commands/CustomShortcuts.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Composition/LanguageChange.h"
#include "Archives/ArchiveService.h"
#include "Composition/UserSettings.h"
#include "Slipway/Controls/CollapsibleSections.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/Notices.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/Operations/FileOperationService.h"
#include "Slipway.Core/Platform/Logger.h"
#include "Slipway.Core/Platform/PlatformCapabilities.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway.Core/Themes/DesktopWallpaper.h"
#include "Shell/ExplorerShortcut.h"
#include "Slipway/Files/FileChooser.h"
#include "Shell/FileClipboard.h"
#include "Shell/FileLauncher.h"
#include "Shell/ForeignMenu.h"
#include "Slipway.Core/Platform/IconStore.h"
#include "Shell/QuickAccessService.h"
#include "Shell/ShellContextMenu.h"
#include "Shell/ThumbnailService.h"
#include "Themes/IconProvider.h"
#include "Slipway/Themes/BackgroundImage.h"
#include "Slipway/Themes/ThemeService.h"
#include "Slipway.Core/Updates/UpdateService.h"
#include "ViewModels/EntryProperties.h"
#include "ViewModels/FileOperationsViewModel.h"
#include "ViewModels/FolderArrangements.h"
#include "ViewModels/FilePreview.h"
#include "ViewModels/FolderLooks.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/WindowParts.h"
#include "Slipway/Updates/UpdateViewModel.h"
#include "ViewModels/ViewOptions.h"
#include "Slipway/Controls/PagePlace.h"
#include "Views/ContextMenu.h"
#include "Views/RunningOperations.h"
#include "Websites/WebsiteDetails.h"

namespace skerry
{

// Creates all long-lived services at startup, in the order of their dependencies.
struct AppServices
{
    AppServices();

    slipway::PlatformCapabilities platform;
    slipway::Logger logger;
    slipway::ErrorReporter errors;
    slipway::DirectoryReader directoryReader;
    ThumbnailService thumbnails;
    slipway::ShellThread shellThread;
    FileLauncher fileLauncher;
    QuickAccessService quickAccess;
    slipway::DesktopWallpaper wallpaper;
    FileClipboard clipboard;
    // A separate thread, because copying may take long. Closing Skerry waits for it.
    slipway::ShellThread operationThread;
    // So that nobody waits for that before deleting something, or for either of them with a new name.
    slipway::ShellThread removalThread;
    slipway::ShellThread changeThread;
    slipway::FileOperationService fileOperations;
    ArchiveService archives;
    // Blocked as long as a menu is open.
    slipway::ShellThread menuThread;
    ShellContextMenu classicMenu;
    // Shared by all tabs.
    std::shared_ptr<UndoHistory> undo{std::make_shared<UndoHistory>()};
    // Waits for the menu host.
    slipway::ShellThread foreignMenuThread;
    ForeignMenu foreignMenu;
    // Blocked while a server does not answer.
    slipway::ShellThread connectionThread;
    DriveConnections driveConnections;
    slipway::IconStore iconStore;
    IconProvider icons;
    ExplorerShortcut explorerShortcut;
    slipway::DialogQueue dialogs;
    slipway::Notices notices;
    RunningOperations operations;
    // Blocked while it looks into large folders and files.
    slipway::ShellThread propertiesThread;
    EntryProperties properties;
    // Blocked during a download.
    slipway::ShellThread internetThread;
    WebsiteDetails websites;
    UserSettings settings;
    slipway::CustomShortcuts shortcuts;
    slipway::LanguageChange languageChange;
    slipway::ThemeService themes;
    winrt::com_ptr<slipway::BackgroundImage> background;
    slipway::FileChooser fileChooser;
    ViewOptions viewOptions;
    FolderArrangements arrangements;
    FolderLooks looks;
    FilePreview previews;
    slipway::WheelScrolling scrolling;
    slipway::CollapsibleSections sections;
    MenuOptions menuOptions;
    ContextMenu contextMenu;
    WindowParts parts;
    slipway::PagePlace settingsPlace;
    slipway::UpdateService updateService;
    slipway::UpdateViewModel updates;
};

} // namespace skerry
