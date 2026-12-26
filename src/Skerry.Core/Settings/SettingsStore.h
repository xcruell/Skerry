#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Domain/FolderArrangement.h"
#include "Domain/FolderLook.h"
#include "Domain/HubItem.h"
#include "Domain/PathMap.h"
#include "Domain/PinnedFolder.h"
#include "Domain/Result.h"

namespace skerry
{

enum class Appearance
{
    // Like Windows.
    System,
    Light,
    Dark,
};

// How the sidebar shows the quick access.
enum class QuickAccessLayout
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

// The color style that the user puts together. Every color is 0xRRGGBB.
struct CustomColors
{
    uint32_t primary{};
    // The second light, in the lower corner of the window. Empty: like primary.
    std::optional<uint32_t> second;
    uint32_t background{};
    uint32_t text{};
    uint32_t subtext{};

    [[nodiscard]] bool operator==(const CustomColors&) const = default;
};

// Where the background image is visible.
enum class ImageArea
{
    Window,
    // Only behind the files and pages, not behind the sidebar and the header.
    Content,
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
    // For example "de-DE". Empty: like Windows.
    std::wstring language;
    // Empty: the standard style.
    std::wstring colorStyle;
    // Empty: the standard theme.
    std::wstring theme;
    // Every start takes another style, which then replaces colorStyle.
    bool usesRandomColorStyle{};
    Appearance appearance{Appearance::System};
    // For all folders without an own arrangement.
    FolderArrangement arrangement;
    bool remembersArrangements{true};
    PathMap<FolderArrangement> folderArrangements;
    PathMap<FolderLook> folderLooks;
    bool restoresTabs{true};
    // Whether the preview starts videos and sounds itself.
    bool playsPreviewAtOnce{};
    OpenTabs openTabs;
    // How much of the space the left pane takes in the split view, from 0 to 1. Empty: half of it.
    std::optional<double> splitShare;
    bool startsWithHub{};
    // Whether Skerry may ask a website for them when the user adds it to the hub.
    bool loadsWebsiteIcons{true};
    bool suggestsWebsiteNames{true};
    // Whether the search also finds what lies in subfolders.
    bool searchesSubfolders{true};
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
    // How fast the mouse wheel scrolls, 1 is normal. Empty: the standard speed.
    std::optional<double> scrollSpeed;
    // Ids of entries that the user removed from the context menu.
    std::vector<std::wstring> hiddenMenuEntries;
    // Ids of the entries of the context menu from top to bottom. Empty: the usual order.
    std::vector<std::wstring> menuOrder;
    // Entries of other programs that have appeared in the context menu.
    std::vector<KnownMenuEntry> foreignMenuEntries;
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
    QuickAccessLayout quickAccessLayout{QuickAccessLayout::Tiles};
    // Ids of the sections of the sidebar and the settings of which only the heading is shown.
    std::vector<std::wstring> collapsedSections;
    // Ids of the opened ones among those that are closed at first.
    std::vector<std::wstring> expandedSections;
    // Empty: never changed.
    std::optional<CustomColors> customDarkColors;
    std::optional<CustomColors> customLightColors;
    // The path of an image behind everything. Empty: none.
    std::wstring backgroundImage;
    ImageArea backgroundArea{ImageArea::Window};
    // From 0 for invisible to 1. Empty: the standard.
    std::optional<double> backgroundOpacity;
    // How clear and how blurred glass is, compared to the standard. Empty: the standard.
    std::optional<double> glassClarity;
    std::optional<double> glassBlur;
};

// Reads and writes the settings file. Entries of the file it does not know, for example from a newer version
// of Skerry, are kept.
class SettingsStore
{
public:
    explicit SettingsStore(std::filesystem::path file);

    // A missing file is not an error, it gives the standard settings.
    [[nodiscard]] Result<Settings> Load() const;
    // Returns the error that prevented saving, if any. With previous, only what differs from it is written,
    // so that several windows do not undo each other's changes.
    [[nodiscard]] std::optional<FileError> Save(const Settings& settings,
                                                const Settings* previous = nullptr) const;

private:
    std::filesystem::path m_file;
};

} // namespace skerry
