#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Domain/BatchNames.h"
#include "Domain/DropAction.h"
#include "Domain/FolderArrangement.h"
#include "Domain/FolderLook.h"
#include "Domain/HubItem.h"
#include "Domain/MenuLayout.h"
#include "Domain/PathMap.h"
#include "Domain/PinnedFolder.h"
#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Settings/Settings.h"
#include "Slipway.Core/Settings/SettingsFile.h"

namespace skerry
{

// How the sidebar shows the entries of a section.
enum class SidebarLayout
{
    SmallTiles,
    Tiles,
    LargeTiles,
    List,
    Icons,
};

// What happens to files that are dragged from Skerry to another program.
enum class OutsideDrop
{
    Copy,
    Move,
    // Windows shows a menu.
    Ask,
};

// The tabs at the moment when Skerry was closed.
struct OpenTabs
{
    std::vector<std::wstring> folders;
    // Both are indexes in folders.
    size_t active{};
    // The tab next to the active one. Empty if the view was not split.
    std::optional<size_t> beside;
    bool isActiveOnRight{};

    [[nodiscard]] bool operator==(const OpenTabs&) const = default;
};

// An entry of another program in the context menu.
struct KnownMenuEntry
{
    std::wstring id;
    std::wstring name;
    // Where it has appeared: extensions such as ".txt", or other ids for folders.
    std::vector<std::wstring> targets;

    [[nodiscard]] bool operator==(const KnownMenuEntry&) const = default;
};

struct Settings
{
    // For somebody who has never used Skerry before.
    [[nodiscard]] static Settings AtFirstStart();

    // What every program with Slipway has.
    slipway::Settings shared{
        .standard = {.scrollSpeed = 0.7, .backgroundOpacity = 0.15, .glass = {.clarity = 0.85, .blur = 0.5}}};
    // For all folders without an own arrangement.
    FolderArrangement arrangement;
    bool remembersArrangements{true};
    PathMap<FolderArrangement> folderArrangements;
    PathMap<FolderLook> folderLooks;
    bool restoresTabs{true};
    // Whether the preview starts videos and sounds itself.
    bool playsPreviewAtOnce{};
    OpenTabs openTabs;
    bool startsWithHub{};
    // Whether Skerry may ask a website for them when the user adds it to the hub.
    bool loadsWebsiteIcons{true};
    bool suggestsWebsiteNames{true};
    // Whether the search also finds what lies in subfolders.
    bool searchesSubfolders{true};
    // Whether it also finds text files by what is in them.
    bool searchesContents{};
    bool showsHiddenFiles{};
    // Without a key, for files that are dropped in Skerry.
    DropHabit insideDrop{DropHabit::LikeExplorer};
    OutsideDrop outsideDrop{OutsideDrop::Copy};
    // Empty until the hub was opened for the first time.
    std::optional<std::vector<HubItem>> hub;
    // Pages can be empty, so the tiles alone do not tell how many there are.
    size_t hubPages{1};
    HubPlacement hubPlacement{HubPlacement::InOrder};
    // Size of the cells, 1 is normal. Empty: the standard size.
    std::optional<double> hubScale;
    // Longer side of a preview in device-independent pixels. Empty: the standard size.
    std::optional<double> tileSize;
    // Size of icon and text in the list and the details, 1 is normal. Empty: the standard size.
    std::optional<double> rowScale;
    // What a row is higher than its icon, in device-independent pixels. Empty: the standard distance.
    std::optional<double> rowSpacing;
    // Whether every second column of the list and the details has a background.
    bool tintsColumns{true};
    // Whether lines separate the entries there.
    bool showsEntryLines{};
    // Size of the icons and tiles in the sidebar, 1 is normal. Empty: the standard size.
    std::optional<double> sidebarScale;
    // Size of the text in the sidebar, 1 is normal. Empty: follows the icons.
    std::optional<double> sidebarTextScale;
    // Space inside of the entries of the sidebar, 1 is normal. Empty: the standard space.
    std::optional<double> sidebarPadding;
    // Between the entries and for the whole sidebar, in device-independent pixels. Empty: the standard.
    std::optional<double> sidebarSpacing;
    std::optional<double> sidebarWidth;
    // Of the sections "This PC", "Drives" and "Cloud folders", in device-independent pixels. Empty: as high
    // as necessary.
    std::optional<double> computerSectionHeight;
    std::optional<double> driveSectionHeight;
    std::optional<double> cloudSectionHeight;
    // How loud videos and sounds are in the preview, from 0 to 1. Empty: the standard.
    std::optional<double> previewVolume;
    // Ids of entries that the user removed from the context menu.
    std::vector<std::wstring> hiddenMenuEntries;
    // The same for those that are hidden at first: which ones the user has added.
    std::vector<std::wstring> shownMenuEntries;
    // The icons at the top of the menu of files and folders, from left to right.
    std::vector<std::wstring> quickMenuEntries{L"cut", L"copy", L"rename", L"delete"};
    // The context menu from top to bottom, see ToOrder. Empty: the usual order.
    std::vector<std::wstring> menuOrder;
    std::vector<MenuGroup> menuGroups;
    // Until the user changes something, the separators follow from the order.
    bool placesMenuSeparators{};
    // Entries of other programs that have appeared in the context menu.
    std::vector<KnownMenuEntry> foreignMenuEntries;
    std::vector<RenameProfile> renameProfiles;
    // Whether dragging changes the order of the blocks there.
    bool arrangesRenameBlocks{};
    // Beside the names there.
    bool showsRenameTimes{};
    // Ids of parts of the window that the user has hidden.
    std::vector<std::wstring> hiddenParts;
    // Ids of the sections of the sidebar from top to bottom. Empty: the usual order.
    std::vector<std::wstring> sidebarSections;
    // Paths of the cloud folders that the user does not want to see.
    std::vector<std::wstring> hiddenCloudFolders;
    bool showsDrivesInThisPc{};
    // While this is off, Skerry does not look for them at all.
    bool showsCloudFolders{};
    // While this is off, Skerry does not look for them either.
    bool showsNetworkDrives{};
    // The quick access of Skerry. Empty until the folders pinned in Windows were taken over once.
    std::optional<std::vector<PinnedFolder>> pinnedFolders;
    SidebarLayout quickAccessLayout{SidebarLayout::Tiles};
    // Of "This PC". Empty: like the quick access, until the user chooses one for either of them.
    std::optional<SidebarLayout> computerLayout;
    // Empty: one below the other, with their usage.
    std::optional<SidebarLayout> driveLayout;
};

// Reads and writes the settings file. Entries of the file it does not know, for example from a newer version
// of Skerry, are kept.
class SettingsStore
{
public:
    explicit SettingsStore(std::filesystem::path file);

    // A missing file is not an error, it gives the standard settings.
    [[nodiscard]] slipway::Result<Settings> Load() const;
    // Returns the error that prevented saving, if any. With previous, only what differs from it is written,
    // so that several windows do not undo each other's changes.
    [[nodiscard]] std::optional<slipway::FileError> Save(const Settings& settings,
                                                         const Settings* previous = nullptr) const;

private:
    slipway::SettingsFile m_file;
};

} // namespace skerry
