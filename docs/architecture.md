# Architecture

A directory of which class is responsible for what. Look here before writing a new class, and add new ones.

Dependencies go in one direction only: `Views` → `ViewModels` → `Skerry.Core`. Core knows neither XAML nor the app.

What other programs need as well (windows, colors, controls, the settings page, updates, reading folders, file operations and more) is in the shared base **Slipway**, a repository of its own. Skerry builds with the folder `../Slipway` if there is one (`Directory.Build.props`), otherwise and for packages with the submodule `external/Slipway`. Its directory is `docs/parts.md` there. Slipway does not know Skerry. `Slipway.Core` is compiled into `Skerry.Core`, `Slipway` into `Skerry.App`.

## Skerry.Core (`src/Skerry.Core`, namespace `skerry`)

| File | Purpose |
|---|---|
| `Platform/SystemMonitor` | Measures processor, memory, graphics card and network through Windows and the graphics driver, without administrator rights. |
| `Platform/ProgramLayout` | Layout of the finished program folder: `Skerry.exe` with the folder `app` next to it. |
| `Platform/FolderArgument` | The folder in the command line of a Skerry that shows only this one ("Open in new window", `--folder`), or the file that another program wants to see there (`--show`). |
| `Language/Texts` | All texts of the interface as one structure, with one file per language (`German.cpp`, `English.cpp` …). |
| `Domain/NavigationHistory` | Visited folders for Back and Forward. |
| `Domain/PinnedFolder` | A folder in the quick access: name and path. |
| `Domain/PathMap` | Something the user has chosen for single folders. Compares paths like Windows and follows when a folder is renamed. |
| `Domain/FolderArrangement`, `Domain/FolderLook` | View and sorting of a folder; color, symbol or own picture of a folder. |
| `Domain/FolderDrawing` | Recolors the drawing of a folder (SVG) and puts a symbol on it. |
| `Domain/IconOutline` | Draws an outline around the content of an own symbol that follows its shape. |
| `Domain/IconContent` | Cuts small symbols out of the empty frame that Windows draws around them, and recognizes symbols that are only black or only white. |
| `Domain/HubItem`, `Domain/HubGrid` | A tile of the hub; the position of all tiles in the grid, one after the other or free. |
| `Domain/SystemOptions`, `Domain/SystemReading` | What a system widget shows, and one measurement of it, with amounts, data rates and temperatures as text. |
| `Domain/TransferSpeed` | How fast a transfer gets on and how long it still takes. |
| `Domain/DoubleClick` | Whether two clicks belong together, by the time and distance set in Windows. Also if the mouse moves a little in between. |
| `Domain/MenuLayout` | The arrangement of the context menu: order, groups and separators, and how entries that are new find their place. |
| `Domain/FileItemFormatter` | Size, date and type of an entry as text, and the description of the selection for the status bar. |
| `FileSystem/SpaceTree` | Measures what takes up the space below a folder. Several threads can work on one tree. Does not follow links, and knows small files only as a sum. Can forget what was deleted, without measuring again. |
| `FileSystem/EntryDetails` | What a file or folder says about itself (times, attributes, target), and the size of everything in a folder. Never opens the content. |
| `FileSystem/DirectoryWatcher` | Reports that something in a folder has changed, whichever program did it. |
| `FileSystem/TextFile` | Reads the beginning of a text file for the preview, and finds a phrase in one. |
| `FileSystem/FileContent` | A checksum of the beginning of a file or of all of it. |
| `FileSystem/DuplicateSearch` | Finds files with the same content below a folder: first by size, then by a checksum of the beginning, then of everything. |
| `FileSystem/FolderComparison` | What differs between two folders with everything below them. |
| `FileSystem/FolderSearch` | Searches a folder and all its subfolders for a name. Reports matches in portions and counts what could not be read. |
| `Domain/DropAction` | Decides between copying and moving when something is dropped, by the keys and the habit that the user has chosen (`DropHabit`). |
| `Domain/EntryGrid` | Calculates where the entries of a folder are, including those outside the screen. |
| `Domain/FileTypes` | Which files are pictures, and which the large preview shows as a picture or text. Fixed lists; only the name decides. |
| `Domain/BatchNames` | New names for several entries by rules that can be combined, the problems of these names, and an order in which none meets a name that is still in use. Also the profiles, which keep such rules under a name. |
| `Archives/ArchiveService` | Packs and unpacks zip files on the thread of the file operations, see [Zip files](#zip-files). |
| `Archives/ZipPacking`, `Archives/ZipUnpacking` | One archive each. The names inside an archive are checked before anything is created. |
| `Archives/ZipFormat` | The connection to miniz: files as streams, names, times and errors. |
| `Archives/ByteProgress` | Counts bytes for the progress and lets the user hold or cancel. |
| `Domain/SectionHeights` | Divides the height of the sidebar among its sections. |
| `Domain/SectionOrder` | Completes and cleans up a stored order. |
| `Shell/FileClipboard` | Cuts, copies and pastes files, also in exchange with the Explorer. Waits for a moment while another program uses the clipboard. |
| `Shell/ThumbnailLoader` | Loads and scales a thumbnail or symbol. Small pictures get hard edges. Skerry reads pictures itself, Windows supplies the rest. |
| `Shell/ThumbnailService` | Background threads, order (newest request first) and cache for thumbnails. Slow previews have threads of their own. |
| `Shell/Shortcut` | What is written in a shortcut (`.lnk`), without looking for its target. |
| `Shell/FileLauncher` | Opens files in their default program or as administrator, shortcuts to folders in Skerry, and the terminal in a folder, plus the Windows dialogs "Open with" and "Properties". |
| `Shell/Terminal` | Opens the command prompt or PowerShell in a folder, on request as administrator. Windows asks for that. |
| `Shell/ShellMenu` | The menu of Windows for files, a folder or the empty area: shows it, reads its entries and runs one of them. |
| `Shell/ShellContextMenu` | The classic Windows menu behind "More options", based on `ShellMenu`. |
| `Shell/SiblingPrograms` | Calloo, Mirrie and Tystie: which files they take, and their icons for files that they open by default, always the largest image in them. |
| `Shell/ForeignEntry` | A menu entry of another program, with an identifier to recognize it again. |
| `Shell/ForeignMenu` | Fetches and runs foreign entries through the helper process, see [Foreign menu entries](#foreign-menu-entries). |
| `Shell/MenuHost` | The other side of `ForeignMenu`, runs in the helper process. |
| `Shell/MenuMessages` | Messages between the two, with checks of all lengths. |
| `Shell/NewFileTypes` | Kinds of files that Windows offers under "New". |
| `Shell/ProgramChoices` | Programs that can open a file. |
| `Shell/QuickAccessService` | Reads the pinned folders from the quick access of Windows, to import them. Changes nothing there. |
| `Shell/CloudFolders` | Finds folders that programs such as Nextcloud and OneDrive have registered in Windows, and the drive of Google Drive. Reads neither their content nor the network. |
| `Shell/SvgImage` | Draws SVG files with Direct2D as thumbnails, because Windows has none for them. Direct2D leaves out text and filters. |
| `Shell/HubSources` | Sources for the hub: the desktop, recently used files and the target of a path. |
| `Shell/RecycleBin` | What is in the recycle bin, where it came from, and giving it back. |
| `Shell/DriveConnections` | Ejecting drives, and connecting and separating network drives. Windows itself asks for passwords. |
| `Shell/ExplorerShortcut` | Redirects Win+E to Skerry and back, for the current user only. Entries of other programs stay untouched. |
| `Websites/WebAddress` | Checks the address of a website. Anything else, such as a program, cannot be opened with it. |
| `Websites/PageHead` | Finds the addresses of its symbols and its name in a web page. |
| `Websites/WebsiteDetails` | Loads the symbol and name of a website, only when its tile is created or changed and only from that website. |
| `Settings/SettingsStore` | Reads and writes `settings.json`. Unknown entries are kept. Saving writes only what has changed, so that several windows do not overwrite each other. |
| `Settings/RenameProfileSettings` | The part of `settings.json` with the profiles for bulk renaming. |

## Skerry.App (`src/Skerry.App`)

| File | Purpose |
|---|---|
| `App.xaml` | Program start: builds the services, opens the main window, reports errors during the start. |
| `Composition/AppServices` | Creates all long-lived services once at the start. Classes receive only the services they need. |
| `ViewModels/ViewOptions` | All sizes the user can change (`SizeKind`: tiles, rows, sidebar, hub and more). |
| `ViewModels/FolderArrangements` | View and sorting per folder, or shared by all if remembering is turned off. |
| `ViewModels/FolderLooks` | Color and symbol per folder. Supplies the matching icon. |
| `ViewModels/HubViewModel` | The tiles of the hub: create, change, sort, place, spread over pages, take over from the desktop. The edit mode remembers the previous state so that changes can be discarded. |
| `ViewModels/MenuOptions` | What the user has made of the context menu: hidden entries, order, groups, separators and presets, including the entries of other programs. |
| `ViewModels/RememberedIds` | A list of names in the settings, such as hidden things. For `MenuOptions`, `WindowParts` and `CloudFoldersViewModel`. |
| `ViewModels/WindowParts` | Which parts of the window the user wants to see. Most are visible until hidden, a few only on request (`isWanted`). Also knows the order of the sections in the sidebar. |
| `ViewModels/FolderViewModel` | State of the folder view: navigation, loading, sorting, messages, thumbnails of the visible entries. |
| `ViewModels/FileOperationsViewModel` | Selection, clipboard and undo. Starts file operations and reports their result. |
| `ViewModels/BulkRenaming` | What the page for bulk renaming applies to, which of these files the user has picked, their order and dates, and the new names before anything changes. `RenameRowViewModel` is one row in its list. |
| `ViewModels/EntryProperties` | Reads the properties of files and folders in the background and calculates the checksum on request. |
| `ViewModels/FilePreview` | Loads the large preview of a file: a picture or the beginning of the text. `MediaPlayback` handles video and sound, only for the kinds in `Domain/FileTypes`. Never reads content from the cloud. |
| `ViewModels/FolderTabs` | The open tabs; `TabList` (Slipway) manages their order. Each has its own folder, selection, search and commands, undo is shared by all. |
| `ViewModels/FileItemViewModel` | An entry as the interface shows it. |
| `ViewModels/SidebarViewModel` | Skerry's own quick access (pin, unpin, sort, import from Windows), the folders of "This PC" and the drives, with `PinnedFolderViewModel` and `DriveViewModel` for one entry each. |
| `ViewModels/PageRequests` | Pages that commands and the sidebar can open. The window decides how. |
| `ViewModels/SpaceMeasurement` | Runs a `SpaceTree` on a few background threads and keeps the result for the window. `SpaceRowViewModel` is one row of it. |
| `ViewModels/CloudFoldersViewModel` | The section with the cloud services. With only one service it shows the content of its folder directly, with several each can be expanded. Reads and watches only what is visible, and never the content of files. `CloudEntryViewModel` is one row in it. |
| `ViewModels/TargetActions` | Actions for a target (selection, tile of the sidebar or open folder) that change no files: open, also in a new tab or window, pin, copy the path, properties, measure. Drives and servers go straight to the window of Windows. |
| `ViewModels/CommandRegistry` | All commands with name, symbol, shortcut and condition. Applies the shortcuts the user has changed. `ForTarget` supplies a command for another target than the selection. Buttons, menus and keys only refer to it. |
| `ViewModels/CommandLists` | Commands with complete names such as "Sort by: Name", and which of them the command search offers. |
| `Views/MainWindow` | Main window. Connects the window frame, tabs and sidebar and shows the folder view of the active tab. Its address bar, the search and the buttons for the hub, bulk renaming, the view and the settings are in the title bar. |
| `Views/AddressBarView` | Navigation and address. Shows the folders of the path as buttons, the first ones in the menu "…" if space is short. The arrow behind a folder lists the folders in it, the first one the usual places. Files can be dropped on them, the middle mouse button opens them in a new tab. A click beside them, F4 or Ctrl+L show the text for editing. Each tab has its own. |
| `Views/SearchView` | Search box in the title bar. Applies to the active tab. Gets wider while it is in use. |
| `Views/TabStripView` | Row with the tabs, visible only from two tabs on, and their menu. `TabStrip` (Slipway) draws it. |
| `Views/FolderView` | A tab: content of the folder and status bar, with shortcuts and messages. `MainWindow` shows its address bar (`Toolbar`) in the title bar. |
| `Views/PaneState` | Whether a tab is active, beside the active one in the split view, or hidden. |
| `Views/ContextMenu` | Determines which commands a right click on entries, the empty area or the sidebar offers, and inserts foreign entries once they are there. |
| `Views/EntryMenu` | The small menu for a single entry on such pages: open, show in its folder, properties, and deleting where the page offers it. |
| `Views/FolderItemsView` | The entries of a folder in all three views, with column headers. |
| `Views/ViewOptionsView` | Choice of view, matching sizes and sorting. |
| `Views/SidebarView` | Sidebar with up to four sections. The arrow of a section collapses it, its name opens a page. Shows the quick access in the form chosen in the settings. |
| `Views/PlacesView` | The pages behind the names of the sections: quick access, this PC, and the cloud services if there are several. |
| `Views/StorageView` | What takes up the space on a drive or in a folder, by folder or as a list of the largest files. |
| `Views/RecycleBinPage`, `Views/DuplicatesPage`, `Views/ComparisonPage` | The recycle bin, files with the same content, and the differences between two folders. They take the place of the active tab, like the settings. |
| `Views/MarkedListView`, `ViewModels/MarkRowViewModel` | The list that these pages share: rows that can be marked, with headings between them. |
| `Views/EntryDragging` | Drags files out of the list and decides where in an entry that is possible. |
| `Views/DetailsColumns` | Width of the columns in the details view, and which of them have enough space. |
| `Views/ColumnStripes` | The soft background behind every second column. |
| `Views/SettingsView` | Page with the settings, arranged by topic, and "About Skerry". Builds only the chosen topic. Takes the place of the active tab, which is paused meanwhile. |
| `Views/MenuCard` | The card for the context menu in the settings: arranging, grouping, hiding and presets. |
| `Views/QuickActionsCard` | The row of icons at the top of the context menu, in the settings: hiding it, and choosing what is in it. |
| `Views/HubView` | The hub, Skerry's own start page. Like the settings it takes the place of the active tab. |
| `Views/HubTiles` | Builds the look of the single tiles and widgets. |
| `Views/HubGroupPanel` | The open hub folder: an area above the hub with the tiles in it. |
| `Views/HubEditing` | Selects tiles in the edit mode, and moves and resizes them alone or together, with mouse or keyboard. |
| `Views/HubRectangle` | Selects several tiles with a frame in the edit mode. |
| `Views/FieldText` | What the user has written in a field, without spaces around it. |
| `Views/HubItemDialog` | Asks for the name and address of a tile. |
| `Views/NetworkDriveDialog` | Asks for the letter and the address of a network drive. |
| `Views/SystemWidget` | Shows the measurements of `SystemMonitor` in the hub as bars, history or numbers. Measures in the background, and only while the widget is visible. |
| `Views/SystemOptionsDialog` | Asks what a system widget shows. |
| `Views/RunningOperations` | Shows running file operations as cards that can be paused and cancelled, and asks the questions. Outlives tabs and windows. |
| `Views/NameClashDialog` | Asks what happens with names that are already in use: replace, keep both or skip. |
| `Views/FolderLookDialog` | Choice of color, symbol or picture for a folder. |
| `Views/PreviewDialog` | Large preview with the space bar. The arrow keys go to the next entry that has a preview. |
| `Views/SidebarSections` | Sections of the sidebar in the settings: show, hide, arrange, with their options. |
| `Views/BulkRenameView` | Page for bulk renaming: profiles, blocks to turn on, and the old and new names beside them. The blocks can be dragged while a button at the top is on. Like the settings it takes the place of the active tab, and closes when that shows another folder. |
| `Views/PropertiesDialog` | Shows what `EntryProperties` finds out, with a button for the window of Windows. |
| `Views/FixedShortcuts` | Shortcuts that cannot be changed, for the list in the settings. `ShortcutsCard` (Slipway) shows those that can. |
| `Views/SidebarLayouts` | The form of each section of the sidebar in the settings: tiles, list, icons, and drives with their usage. |
| `Views/QuickAccessView` | The lists for cleaning up and importing, part of the settings. |
| `Controls/RenameBox` | Text box for a new name. |
| `Controls/DeletionQuestion` | Question before something is deleted permanently. |
| `Controls/MediaPlayback` | Plays video and sound in the preview, with its own buttons and sliders. |
| `Controls/FileDrag` | Dropping files, also from other programs, and from those that create the files only once they are dropped, such as WinRAR. |
| `Controls/SelectionRectangle` | Selects entries with a frame that is drawn with the mouse. |
| `Controls/ItemsFocus` | Keyboard focus in a list whose entries change. |
| `Controls/EntryGridLayout` | Arranges the entries by `EntryGrid`. Replaces the layouts of WinUI, which could crash when the window got smaller. |
| `Controls/HubLayout` | Arranges the tiles of the hub by `HubGrid`. |
| `Controls/TileCarrying` | Drags tiles of the sidebar into the hub while it is being edited. Stays within the window and never moves files. |
| `Controls/SectionStack` | Arranges the sections of the sidebar and sets their heights in one pass. Limits that an event changed afterwards made WinUI crash. |
| `Controls/SectionResizing` | "Unlock" and "lock" for the height of a section. |
| `Controls/SizeSlider` | `ValueSlider` for one of the sizes in `ViewOptions`. |
| `Controls/WheelSizing` | Ctrl and the mouse wheel change a size in `ViewOptions`. |
| `Themes/DriveTemplates.xaml` | Look of a drive, in the sidebar and the hub. |
| `Themes/FolderTemplates.xaml` | Look of a folder in the sidebar, for each form of the quick access. |
| `Themes/Metrics.xaml` | Sizes and spacing that only Skerry has. |
| `Themes/Address.xaml`, `Themes/ColumnHeader.xaml`, `Themes/Hub.xaml`, `Themes/Rename.xaml`, `Themes/SectionResizing.xaml`, `Themes/SelectionFrame.xaml`, `Themes/Sidebar.xaml`, `Themes/Tile.xaml` | Look and states of the address, the column headers, the hub, the rename box, the handles between sections, the selection frame, the sidebar and the tiles. |
| `ProgramVersion.h` | The only place for the version number. |
| `Skerry.rc` | Program icon and version details of the `.exe`. The source of the icon is `assets/icons/app/skerry.svg`; the `.ico` next to it is made from it (16 to 256 pixels). `docs/design/skerry-logo.svg` is the logo as a single file to pass on. |
| `Themes/IconProvider` | The only place that knows icon files, based on the one of Slipway. Also assigns icons to file types. New icons must be added to `Skerry.App.vcxproj` as well. |

### Languages

No text for the user is written directly in code or XAML, everything comes from `CurrentTexts()`. The language applies to the whole process and changes only when the user chooses another one. This is the only exception to the rule "no global state": otherwise every class that creates an error message would have to be given the texts.

Texts on the screen do not change by themselves. After a new choice `slipway::LanguageChange` therefore opens a second window with the same tabs in the same place (`MainWindow::HandOver`) and closes the old one only when the new one is drawn. Services that belong to a window (`ThemeService`, `BackgroundImage`) belong to the new one from then on.

Without a choice Skerry follows Windows, and falls back to English. The log and the names of operations (`Guard`) are always English.

A new language is first added to Slipway (`Language/Language.h`, `Language.cpp`, a file of texts, and its flag as `assets/icons/flags/<tag>.svg`). In Skerry it needs a file next to `German.cpp`, entries in `Texts.h`, `Texts.cpp` and `Skerry.Core.vcxproj`, and the language folder of WinUI in `package.ps1`.

### How the window works without a frame

`WindowFrame` extends the content over the whole window (`WM_NCCALCSIZE`). The window style stays unchanged, which keeps the shadow, snapping and the system menu working. Through `InputNonClientPointerSource` Windows learns which areas are title bar, border or maximize button. Buttons and text boxes in `WindowTitleBar.Center` and `WindowTitleBar.Tools` are registered as `Passthrough` and work normally. Everything between them moves the window.

Round corners: Windows 11 rounds them itself. On Windows 10 the window is transparent and only the rounded area in `MainWindow` is painted. Windows, however, always puts a tinted sheet behind transparent areas, and its shadow brings a square frame. The window therefore gets a rounded shape (`SetWindowRgn`), and `WindowShadow` draws the shadow. Maximized and snapped windows have square corners, and the shape becomes rectangular instead of being removed: otherwise Windows 10 shows the content in full screen shifted by the width of the frame. The shape covers only the content, because a maximized window reaches beyond the screen and would otherwise be visible on neighboring monitors and the taskbar. Since the shape takes away some of the area for resizing, the edges close to a corner count as the corner too (`WindowFrame::ConnectCorners`).

A new title must not make Windows paint its old title bar either. `WindowFrame` takes the style `WS_CAPTION` away for that moment. Never `WS_VISIBLE`: DWM then sometimes shows one frame without the window, which was visible as a flicker with every quick change of the folder.

While the user moves or resizes the window, `WindowFrame` does not adapt the shape and corner areas, only on release. The shadow consists of four strips instead of one large area. Both keep resizing smooth.

`AppWindow` and `InputNonClientPointerSource` do not support weak references. `winrt::auto_revoke` crashes with them, so their events are unregistered in `WindowFrame::Disconnect`.

At the start `WindowFrame::HideUntilDrawn` keeps the window invisible (`DWMWA_CLOAK`) until the interface has been drawn once. Otherwise an empty window and single parts would be visible for a moment. Then it fades in. Until that moment the frame keeps Windows from painting its old title bar, which was visible as a bright bar.

### Waiting for the next start

Only if it is turned on in the settings: when the last window closes, Skerry starts a second process that prepares its window and stays invisible (`StandbyProcess` in Slipway). The next start hands over to it, so the window is there almost at once. There is never more than one. It ends itself when the settings or the program have changed, because its window would be outdated. It costs about 250 MB of memory, therefore it is off by default.

### How a folder is loaded

`FolderViewModel` empties the list, reads and sorts in the background and returns to the UI thread. Changing the folder cancels the running operation through `std::stop_token`. Only entries on the screen have thumbnails: `FolderItemsView` reports which ones appear and disappear.

### How a thumbnail is made

Previews of 3D models, raw photos and new `.exe` files take up to several seconds, and Windows makes all files behind them wait. `ThumbnailService` therefore has two groups of threads:

1. The fast one supplies pictures (Skerry reads them itself), previews stored by Windows, and for everything else the symbol of the file type at once.
2. The slow one then loads the real preview, which replaces the symbol.

Files that are only in the cloud keep the symbol, so that they are not downloaded.

### Quick access

Skerry keeps its own list in `settings.json` (`pinnedFolders`). If the entry is missing, `SidebarViewModel` takes over the folders from Windows once at the start. After that the two lists are independent.

Skerry looks for cloud folders only while the user has that section turned on (`showsCloudFolders`, off by default).

`FolderItemsView` replaces the entries only after the focus has left them (`ItemsFocus::RunWithoutFocus`). The `ItemsRepeater` holds on to the element with the focus and would otherwise keep using it with old content and an old template.

### Changes by other programs

`DirectoryWatcher` reports only that something has changed, not what. Skerry then reads the folder again and changes only the differences. That way no list of changes can overflow, and many changes in quick succession cause only one reading.

While a folder is being watched, Windows does not allow the folders above it to be renamed. Only the active tab therefore watches. The others read again as soon as they become visible (`FolderViewModel::Pause` and `Resume`).

### How files are changed

`FileOperationsViewModel` calls `FileOperationService` (Slipway), which works on three `ShellThread`s of its own: one for copying and moving, one for deleting and undoing, one for creating and renaming. Long copying holds up neither these nor thumbnails and the sidebar. An operation that still waits for others ends as soon as the user cancels it (`PostOperation` in Slipway). Afterwards `FolderViewModel::Reload` reads the folder again and changes only what differs. Scroll position, thumbnails and selection are kept.

`RunningOperations` shows the progress and passes pausing and cancelling on through `OperationControl` (Slipway). Names that are already in use are looked for before anything changes, and asked about once. Windows itself still asks about missing permissions, files in use and names that are taken only during the operation. Replaced files do not go to the recycle bin and cannot be restored. If Skerry is closed during an operation, `MainWindow` asks first.

### Zip files

A second window is a second process with the folder in its command line. It leaves the tabs and the position of the window in the settings to the others. The settings file only ever gets what has changed, so that several windows do not undo each other's changes.

`ArchiveService` uses miniz (`external/miniz`) because Windows offers no zip functions that show progress, can be cancelled and handle every name. It only creates new files and folders: the archive or the folder gets a free name, so nothing is ever replaced. Linked folders are left out, so that nothing runs in circles. Names in an archive that lead out of the target folder, or that Windows does not allow, stop the unpacking before it begins. What is incomplete after an error or cancelling goes to the recycle bin through `FileOperationService::RecycleNow`. Undo recycles the result.

### Dragging and selecting with the mouse

`ChooseDropAction` in Core decides whether dropping copies or moves. Without a key it follows the setting `insideDrop`. Skerry always does the moving itself. The source program is therefore **not** told about a move: it would delete the originals as well, possibly before they have arrived.

WinUI does all of the dragging. The function of Windows (`DoDragDrop`) does not work: WinUI receives the mouse in a way that function does not know, and the window freezes until the button is released. The drawback: WinUI does not tell other programs which mouse button is pressed. The Explorer then takes the drag for one with the right button and may ask with a menu. Skerry therefore allows only one action, which can be chosen in the settings (`OutsideDrop`), or all of them with a menu. With Ctrl or Shift pressed the Explorer always asks, which Skerry cannot change. WinUI also asks for the action only when the mouse moves, so after pressing Ctrl the text changes only then. `FileDrag` recognizes files that stay within Skerry by a mark of its own. The restriction does not apply to them.

The picture at the mouse pointer takes WinUI a noticeable time, although the files are ready after about 10 ms. `DragPicture` (Slipway) bridges this time with its own and disappears with the first `DragEnter` or `DragOver`, so that both are never visible together. The own picture is made invisible before it is removed, because XAML may otherwise go on drawing it until something else changes.

WinUI keeps unused tiles of an `ItemsRepeater` with the template and hands them to every list with the same template. If several such lists change at the same time, WinUI stops with an error. Every list therefore needs a template of its own, that is, its own instance of `FolderTemplates` or `DriveTemplates`.

`MediaPlayback` uses the player of WinUI and the codecs of Windows, but not its control bar, which uses the symbol fonts of Windows. Files that are only in the cloud are never played, because they would be downloaded. On closing, the player releases the file at once. It starts by itself only if the user has turned that on (`playsPreviewAtOnce`).

WinUI keeps the text at the mouse pointer until somebody changes it. `RefuseDrop` therefore hides it over places that take no files. `MainWindow` calls it for the whole window, as far as no view handles the drag itself.

Color, symbol and view of a folder belong to its path. When Skerry moves or renames it, they follow (`FileOperationsViewModel::FollowMoves`), also on undo. Skerry does not notice what other programs move.

While `ItemsView` loses entries, reading its selection can fail. `FolderItemsView::ChangeSelection` therefore reads it only when all changes are done.

In the list and the details the name drags the file, and the free space beside it draws the selection frame. WinUI checks `CanDrag` when the button is pressed, so `EntryDragging::Prepare` sets it earlier, when the mouse moves over the entry.

The frame also covers entries that have been scrolled out of view and no longer have an element. `EntryGrid` calculates their position.

### Hub

If the user wants, the hub replaces the start page and an empty desktop. Its tiles are in `settings.json` (`hub`): programs, files, folders, websites, headings, notes, clock, drives, recently used files and the system widget. Websites open in the default browser. Skerry loads their symbol once from the website itself and keeps the copy until the tile is changed. When a tile is created it also suggests the name of the website. Both can be turned off.

A hub folder (`HubItemKind::Group`) is a tile with other tiles in it, and cannot hold another folder. Closed, it shows the first ones small. Tiles get into it by dragging in the edit mode or from the context menu. If the tiles keep a fixed order, only the menu works, because dragging already means sorting there.

Tiles show the real symbol of a program. If a file is only in the cloud, `ThumbnailService` sees that from its attributes and uses the symbol of the file type.

### Search

`FolderViewModel::Search` filters the names in the open folder. If turned on, `FolderSearch` also searches the subfolders in the background. Hidden folders, links to folders and folders that are only in the cloud are left out, and the search ends after 2000 matches. Matches from subfolders are not watched. Changing the folder clears the search, and so do files created or pasted in Skerry, so that they are visible.

Shortcuts for files (`Command::isForContent`) do not apply while the user types or a dialog is open. Otherwise Delete in the address bar would delete files.

### Updates

Searching and downloading need one click each. The installation starts with a click or when Skerry is closed. A running `.exe` cannot be replaced, so the new version installs itself:

1. Skerry downloads the zip to `%LOCALAPPDATA%\Skerry\updates`, checks it against the checksum from GitHub and unpacks it with the `tar.exe` of Windows.
2. It starts the new `app\Skerry.exe` from there with `--install-update` and ends.
3. The new version waits for that, moves the old files into the subfolder "Previous version", copies itself to their place and puts the subfolder into the recycle bin. If something goes wrong, the old files come back.
4. It starts Skerry in its usual place with `--updated`, which removes the download.

If the user only closed Skerry, the arguments are `--install-update-silently` and `--updated-silently`: no window opens then, and the second program only removes the download. If another window of the same Skerry is still open, or Windows is shutting down, nothing is installed on closing.

Only entries in `app\package-contents.txt`, the list made by `package.ps1`, are exchanged: `Skerry.exe` and the folder `app`. The user's own files next to them stay. The folder `app` is replaced as a whole. Without this list, for example in versions built by oneself, Skerry offers no installation.

For a release: raise the version in `ProgramVersion.h`, run `package.ps1`, create a release on GitHub with the tag `v` + version and attach the zip unchanged, along with the single `.exe`. Updates use only the zip.

### Glass

Windows blurs what is behind a window only while its transparency effects are turned on. `DesktopGlass` therefore chooses by itself and switches at once when that setting changes:

- **On:** `WindowBackdrop` shows the real screen behind Skerry. Windows 11 has an official setting for this (`DWMWA_USE_HOSTBACKDROPBRUSH`), Windows 10 only the undocumented function `SetWindowCompositionAttribute` (`WindowFrame::RequestDesktopPicture`).
- **Off:** Skerry paints the blurred wallpaper of the desktop where it would be behind the window. Other windows are not visible then.

Both ways calculate with the same `GlassMaterial`. It presses every color behind it into a fixed range of brightness, which keeps text readable up to 50 % transparency. The contrast mode of Windows turns the glass off.

The user sets transparency and blur (`GlassLook`), and `Adjust` works them into the theme. 50 % transparency is the default and the most at which text is readable everywhere; the tests check several positions. Above that, the tint and the brightness limits of the window disappear (`WindowTheme::openness`), which a note in the settings explains. Dialogs and menus stay readable. The screen never gets completely sharp, even at 0 % blur, because Windows blurs it beforehand. The painted wallpaper always has the same blur.

While the user drags a slider or changes the color style, `WindowBackdrop` changes only values of the existing brush. A new brush needs a moment in which the screen would be visible uncovered. For the same reason the glass stays on at 0 % transparency, only opaque.

The large areas (`Pane`) are only slightly brightened and no glass of their own. A glass brush would draw the background image behind it a second time, and its opacity would be wrong.

In the glass theme the two lights lie in front of the areas (`ThemeService::ArrangeLayers`), so that the sliders do not change them. Behind them they would be rounded twice and show rings at low blur.

Menus are glass too (`PopupGlass`). For that they must stay within the window, because the brush sees only what is in the same window. In low windows they may reach beyond it and are opaque then (`Popup`), as the small flyouts always are: in a `FlyoutPresenter` the brush sees nothing behind it. `WindowFrame` keeps menus usable that lie above the title bar.

### Shadow when the window is restored

Windows shows the shadow windows at once when the main window returns from the taskbar, although it is still on its way. `WindowShadow` refuses that (`SW_PARENTOPENING`). `WindowFrame` waits for the animation and then fades the shadow in. Windows does not report its end; the waiting time was measured. If animations are turned off in Windows, the shadow appears at once.

### Classic Windows menu

`ShellContextMenu` runs on a `ShellThread` of its own with an invisible window, because the thread is busy as long as the menu is open. Extensions of other programs run in the process of Skerry meanwhile.

### Foreign menu entries

For Skerry's own menu the extensions of other programs run in `Skerry.MenuHost.exe` (`src/Skerry.MenuHost`), so that a crash or hang there does not take Skerry with it. The helper process starts with the first right click and stays for the next ones. It ends with Skerry, because the pipe closes then. If it does not answer for 15 seconds, the next right click ends it. While it waits for Skerry it keeps answering messages: Windows sends some news to all windows, and a window without an answer would make other programs hang.

- `ContextMenu` waits 150 ms at most. What is still missing then gets a grayed-out place and is filled in later, so that nothing moves under the mouse.
- After running an entry the helper process stays until the started program is done. The next menu gets a new one.
- `ShellMenu` leaves out what Skerry offers itself, and the submenus "New", "Send to" and "Include in library", because Windows fills them only when they are opened.

The shell supplies colors that are not multiplied by their opacity (measured on Windows 10). `ThumbnailLoader` converts them, because WinUI expects that.

## Skerry.Launcher (`src/Skerry.Launcher`)

Only a project file, the code comes from `Slipway.Launcher`. It becomes the small `Skerry.exe` next to `app` in the finished program folder. It starts `app\Skerry.exe` and ends. If the folder is missing, it explains that the zip must be unpacked completely. It compiles the few files it needs itself, because it has to do without the C++ runtime. It is not needed during development, `run.ps1` starts Skerry directly.

The same program is also the single `.exe`: `package.ps1` puts the whole program folder into it as a compressed resource. At the first start it unpacks it to `%LOCALAPPDATA%\Programs\Skerry`, the usual place for programs of one user, and starts it from there. That folder never changes, so Win+E and pinned symbols keep working. `app\unpacked.txt` gets its content last. If it is empty, unpacking was interrupted and begins again.

What a start does if a version is already there:

- The same or a newer one, for example after an update from within Skerry: it is started as it is.
- An older one: the new version unpacks itself to `%LOCALAPPDATA%\Skerry\updates` and replaces it like every other update. The old files go to the recycle bin. If the old version is still open, a message asks to close it first.
- Something else: nothing is touched, and a message names the folder.

Up to 0.3.0 every version had a folder of its own in `%LOCALAPPDATA%\Skerry\program`. Skerry moves those to the recycle bin at its start, unless they are newer or still running. If Win+E or the entry for other programs led there, it leads to the new place first.

## Tests (`tests/Skerry.Core.Tests`)

CppUnitTest from Visual Studio, built with AddressSanitizer.

| File | Purpose |
|---|---|
| `TestFolder` | A fresh folder in `%TEMP%\SkerryTest` that cleans up after itself. The only place that may delete directly. |

## Building

| File | Purpose |
|---|---|
| `build.ps1`, `test.ps1`, `run.ps1` | Build, test, start. |
| `package.ps1` | Builds from scratch with `ProgramPackage.ps1` of Slipway and puts the finished program folder, a zip and the single `.exe` into `build/Package`. They include the Visual C++ runtime and all license texts. Of the language folders of WinUI only those of Skerry's languages stay. |
| `scripts/Slipway.ps1` | Finds Slipway, fetches it if necessary and offers its build functions. |
| `scripts/UpdateSlipway.ps1` | Sets the submodule to the newest version on GitHub. |
| `Directory.Build.props` | Output folder, packages and Windows SDK for all projects. |
| `Cpp.Common.props` | Compiler and linker rules for all projects. |

All output is in `build/`, NuGet packages in `packages/`. The `packages.lock.json` files fix the versions of the packages and belong in the repository.

COM pointers are `wil::com_ptr` in Core, which does not use C++/WinRT, and `winrt::com_ptr` in the app.
