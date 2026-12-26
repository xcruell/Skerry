#pragma once

#include "Slipway.Core/Language/Phrase.h"

namespace skerry
{

using slipway::Phrase;

// Everything Skerry shows to the user. Every language has a file with one of these.
struct Texts
{
    // Window and controls
    Phrase<> address;
    Phrase<> foldersAbove;
    Phrase<> folderContents;
    Phrase<> searchHere;
    Phrase<> newName;
    Phrase<> search;

    // Names of keys
    Phrase<> middleClick;

    // Commands
    Phrase<> back;
    Phrase<> forward;
    Phrase<> up;
    Phrase<> refresh;
    Phrase<> name;
    Phrase<> modified;
    Phrase<> type;
    Phrase<> size;
    Phrase<> ascending;
    Phrase<> descending;
    Phrase<> tiles;
    Phrase<> list;
    Phrase<> details;
    Phrase<> enlarge;
    Phrase<> shrink;
    Phrase<> resetSize;
    Phrase<> newFolder;
    Phrase<> cut;
    Phrase<> copy;
    Phrase<> paste;
    Phrase<> rename;
    Phrase<> preview;
    Phrase<> newNames;
    Phrase<> replaceText;
    Phrase<1> renameItems;
    Phrase<> firstNumber;
    Phrase<> invalidNumber;
    Phrase<> patternHint;
    Phrase<> searchedText;
    Phrase<> replacement;
    Phrase<> recycle;
    Phrase<> deletePermanently;
    Phrase<> undo;
    Phrase<1> recycled;
    Phrase<> nextTab;
    Phrase<> previousTab;
    Phrase<> goToTab;
    Phrase<> reopenTab;
    Phrase<> switchPane;
    Phrase<> open;
    Phrase<> openInNewTab;
    Phrase<> openBeside;
    Phrase<> showInFolder;
    Phrase<> openWith;
    Phrase<> newEntry;
    Phrase<> newFile;
    Phrase<> chooseProgram;
    Phrase<> foreignEntryFailed;
    Phrase<> pin;
    Phrase<> unpin;
    Phrase<> addToHub;
    Phrase<> changeLook;
    Phrase<> pinAndUnpin;
    Phrase<> copyPath;
    Phrase<> openTargetLocation;
    Phrase<> runAsAdministrator;
    Phrase<> openTerminal;
    Phrase<> createLink;
    Phrase<1> linkName;
    Phrase<> targetMissing;
    Phrase<> terminalFailed;
    Phrase<> invertSelection;
    Phrase<> properties;
    Phrase<> classicMenu;

    // View
    Phrase<> view;
    Phrase<> tileSize;
    Phrase<> rowSize;
    Phrase<> rowSpacing;
    Phrase<> iconSize;
    Phrase<> textSize;
    Phrase<> textFollowsIcons;
    Phrase<> entryPadding;
    Phrase<> entrySpacing;
    Phrase<> width;
    Phrase<> hubTileSize;
    Phrase<> sortBy;
    Phrase<> order;
    Phrase<> sort;
    Phrase<> useViewForAll;
    Phrase<> smallTiles;
    Phrase<> largeTiles;
    Phrase<> iconsOnly;

    // Folder
    Phrase<> loading;
    Phrase<> cannotPlay;
    Phrase<> play;
    Phrase<> pause;
    Phrase<> mute;
    Phrase<> unmute;
    Phrase<> volume;
    Phrase<> playbackPosition;
    Phrase<> emptyFolder;
    Phrase<> nothingFound;
    Phrase<> searchSubfolders;
    Phrase<> searchingSubfolders;
    Phrase<1> searchLimit;
    Phrase<1> skippedFolders;
    Phrase<> oneItem;
    Phrase<1> items;
    Phrase<2> itemsShown;
    Phrase<1> hiddenItems;
    Phrase<> noPreview;
    Phrase<> folder;
    Phrase<> file;
    Phrase<1> fileOfType;
    Phrase<> folderFailed;
    Phrase<> notWatched;
    Phrase<1> selected;
    Phrase<1> sizeWithoutFolders;

    // Sidebar
    Phrase<> quickAccess;
    Phrase<> thisPc;
    Phrase<> desktop;
    Phrase<> documents;
    Phrase<> downloads;
    Phrase<> music;
    Phrase<> videos;
    Phrase<> drives;
    Phrase<2> spaceFree;
    Phrase<> unavailable;
    Phrase<> networkDrive;
    Phrase<> localDrive;
    Phrase<> pinHere;
    Phrase<> importFromWindows;
    Phrase<> importMarked;
    Phrase<> importHint;
    Phrase<> nothingToImport;
    Phrase<> tidyUp;
    Phrase<> removeMarked;
    Phrase<> tidyUpHint;
    Phrase<> noPinnedFolders;
    Phrase<> unlockHeight;
    Phrase<> lockHeight;
    Phrase<> usualHeight;
    Phrase<> dragHeight;
    Phrase<1> lookOf;
    Phrase<> folderColor;
    Phrase<> folderSymbol;
    Phrase<> usualColor;
    Phrase<> ownColor;
    Phrase<> noSymbol;
    Phrase<> symbolPlate;
    Phrase<> ownImage;
    Phrase<> outline;
    Phrase<> outlineColor;
    Phrase<> outlineWidth;
    Phrase<> resetLook;
    Phrase<> done;
    Phrase<> hub;
    Phrase<> add;
    Phrase<> addFile;
    Phrase<> addFolder;
    Phrase<> addWebsite;
    Phrase<> website;
    Phrase<> websiteHint;
    Phrase<> invalidWebsite;
    Phrase<> reloadIcon;
    Phrase<> heading;
    Phrase<> note;
    Phrase<> noteHint;
    Phrase<> clock;
    Phrase<> recent;
    Phrase<> nothingRecent;
    Phrase<> system;
    Phrase<> systemValues;
    Phrase<> processor;
    Phrase<> memory;
    Phrase<> graphicsCard;
    Phrase<> graphicsMemory;
    Phrase<> graphicsTemperature;
    Phrase<> network;
    Phrase<> display;
    Phrase<> bars;
    Phrase<> curves;
    Phrase<> numbers;
    Phrase<> updateEvery;
    Phrase<> showTitle;
    Phrase<> networkUnit;
    Phrase<> temperatureUnit;
    Phrase<> systemOrderHint;
    Phrase<> addDesktop;
    Phrase<> hubHint;
    Phrase<> edit;
    Phrase<> remove;
    Phrase<> smallTile;
    Phrase<> wideTile;
    Phrase<> largeTile;
    Phrase<> save;
    Phrase<> editHub;
    Phrase<> addPage;
    Phrase<> removePage;
    Phrase<> previousPage;
    Phrase<> nextPage;
    Phrase<> moveToPage;
    Phrase<1> pageNumber;
    Phrase<> saveChanges;
    Phrase<> discardChanges;
    Phrase<> hubPlacement;
    Phrase<> placeInOrder;
    Phrase<> placeFreely;
    Phrase<> hubPlacementHint;
    Phrase<> websites;
    Phrase<> loadWebsiteIcons;
    Phrase<> suggestWebsiteNames;
    Phrase<> websitesHint;

    // File operations
    Phrase<1> quoted;
    Phrase<1> moveTo;
    Phrase<1> copyTo;
    Phrase<2> copyingTo;
    Phrase<2> movingTo;
    Phrase<1> deletingItems;
    Phrase<> restoring;
    Phrase<> isWaiting;
    Phrase<1> timeLeft;
    Phrase<> nameClashes;
    Phrase<1> nameClashesIn;
    Phrase<> forAll;
    Phrase<> incomingEntry;
    Phrase<> existingEntry;
    Phrase<> newer;
    Phrase<> larger;
    Phrase<> skip;
    Phrase<> replace;
    Phrase<> keepBoth;
    Phrase<> proceed;
    Phrase<1> moreClashes;
    Phrase<> stillTransferring;
    Phrase<> stillTransferringHint;
    Phrase<> cancelAndClose;
    Phrase<> keepRunning;
    Phrase<1> deleteQuestion;
    Phrase<> deleteWarning;
    Phrase<1> cannotOpen;
    Phrase<1> cannotCopy;
    Phrase<1> cannotMove;
    Phrase<1> cannotRename;
    Phrase<1> cannotCreate;
    Phrase<1> cannotDelete;
    Phrase<1> cannotRestore;
    Phrase<> clipboardFailed;
    Phrase<> propertiesFailed;
    Phrase<> classicMenuFailed;
    Phrase<> draggingFailed;

    // Settings
    Phrase<> sidebar;
    Phrase<> folderView;
    Phrase<> visibleInHeader;
    Phrase<> visibleInSidebar;
    Phrase<> drivesInThisPc;
    Phrase<> hideDriveUsage;
    Phrase<> sidebarOrderHint;
    Phrase<> networkDrives;
    Phrase<> networkDrivesHint;
    Phrase<> cloudFolders;
    Phrase<> noCloudFolders;
    Phrase<> noCloudServiceChosen;
    Phrase<> cloudFoldersHint;
    Phrase<> logoAndName;
    Phrase<> hubButton;
    Phrase<> viewButton;
    Phrase<> contextMenu;
    Phrase<> contextMenuHint;
    Phrase<> foreignEntries;
    Phrase<> foreignEntriesHint;
    Phrase<> showAll;
    Phrase<> hideAll;
    Phrase<> resetOrder;
    Phrase<> iconCredits;
    Phrase<> sizes;
    Phrase<> sizesHint;
    Phrase<> resetSizes;
    Phrase<> behavior;
    Phrase<> restoreTabs;
    Phrase<> playPreviewAtOnce;
    Phrase<> startWithHub;
    Phrase<> rememberViews;
    Phrase<> outsideDrop;
    Phrase<> move;
    Phrase<> ask;
    Phrase<> outsideDropHint;
    Phrase<> openWithWinE;
    Phrase<> winEHint;
    Phrase<1> winETaken;
    Phrase<> anyLetter;
    Phrase<> typeToFind;

    // Updates

    // Errors
    Phrase<1> programMissing;
    Phrase<> notAnImage;
};

// In the language of slipway::CurrentLanguage().
[[nodiscard]] const Texts& CurrentTexts() noexcept;

extern const Texts German;
extern const Texts English;
extern const Texts French;
extern const Texts Spanish;
extern const Texts Italian;
extern const Texts Portuguese;
extern const Texts Russian;
extern const Texts Chinese;
extern const Texts Japanese;
extern const Texts Korean;

} // namespace skerry
