#pragma once

#include "Language/Phrase.h"

namespace skerry
{

// Everything Skerry shows to the user. Every language has a file with one of these.
struct Texts
{
    // Window and controls
    Phrase<> minimize;
    Phrase<> maximize;
    Phrase<> restore;
    Phrase<> close;
    Phrase<> cancel;
    Phrase<> address;
    Phrase<> folderContents;
    Phrase<> searchHere;
    Phrase<> quickActions;
    Phrase<> newName;
    Phrase<> search;

    // Names of keys
    Phrase<> controlKey;
    Phrase<> shiftKey;
    Phrase<> altKey;
    Phrase<> deleteKey;
    Phrase<> enterKey;
    Phrase<> leftKey;
    Phrase<> rightKey;
    Phrase<> upKey;
    Phrase<> plusKey;
    Phrase<> minusKey;
    Phrase<> commaKey;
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
    Phrase<> enlargeTiles;
    Phrase<> shrinkTiles;
    Phrase<> resetTileSize;
    Phrase<> newFolder;
    Phrase<> cut;
    Phrase<> copy;
    Phrase<> paste;
    Phrase<> rename;
    Phrase<> recycle;
    Phrase<> deletePermanently;
    Phrase<> undo;
    Phrase<> newTab;
    Phrase<> closeTab;
    Phrase<> nextTab;
    Phrase<> previousTab;
    Phrase<> open;
    Phrase<> openInNewTab;
    Phrase<> openWith;
    Phrase<> pin;
    Phrase<> unpin;
    Phrase<> pinAndUnpin;
    Phrase<> copyPath;
    Phrase<> properties;
    Phrase<> classicMenu;

    // View
    Phrase<> view;
    Phrase<> tileSize;
    Phrase<> sortBy;
    Phrase<> order;
    Phrase<> sort;
    Phrase<> smallTiles;
    Phrase<> largeTiles;
    Phrase<> iconsOnly;

    // Folder
    Phrase<> loading;
    Phrase<> emptyFolder;
    Phrase<> nothingFound;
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
    Phrase<1> activeTab;
    Phrase<1> tab;
    Phrase<1> selected;
    Phrase<1> sizeWithoutFolders;

    // Sidebar
    Phrase<> quickAccess;
    Phrase<> thisPc;
    Phrase<> desktop;
    Phrase<> documents;
    Phrase<> downloads;
    Phrase<> music;
    Phrase<> pictures;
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

    // File operations
    Phrase<1> quoted;
    Phrase<1> moveTo;
    Phrase<1> copyTo;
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
    Phrase<> settings;
    Phrase<> closeSettings;
    Phrase<> colorStyle;
    Phrase<> mode;
    Phrase<> light;
    Phrase<> dark;
    Phrase<> language;
    Phrase<> languageLikeWindows;
    Phrase<> languageHint;
    Phrase<> scrolling;
    Phrase<> scrollSpeed;
    Phrase<1> wheelSpeed;
    Phrase<> contextMenu;
    Phrase<> contextMenuHint;
    Phrase<> updates;
    Phrase<> about;
    Phrase<1> license;
    Phrase<> iconCredits;
    Phrase<> openLicenses;
    Phrase<1> madeBy;
    Phrase<> customStyle;
    Phrase<> customColorsHint;
    Phrase<> primaryColor;
    Phrase<> secondaryColor;
    Phrase<> textColor;
    Phrase<> subtextColor;
    Phrase<> lowContrast;
    Phrase<> resetColors;

    // Updates
    Phrase<> updateNotSearched;
    Phrase<> updateSearching;
    Phrase<> updateNothingPublished;
    Phrase<> updateUpToDate;
    Phrase<2> updateFound;
    Phrase<1> updateFoundSelfBuilt;
    Phrase<2> updateDownloading;
    Phrase<1> updateDownloaded;
    Phrase<> updateInstalling;
    Phrase<> download;
    Phrase<> installAndRestart;
    Phrase<> searchForUpdates;
    Phrase<> oldVersionKept;
    Phrase<1> oldFilesRemain;
    Phrase<1> oldFilesNotPutBack;

    // Errors
    Phrase<1> errorOccurred;
    Phrase<1> logFile;
    Phrase<1> logFailed;
    Phrase<> unknownError;
    Phrase<> settingsNotRead;
    Phrase<> settingsNotSaved;
    Phrase<1> programMissing;
    Phrase<> accessDenied;
    Phrase<> notFound;
    Phrase<> inUse;
    Phrase<> driveUnavailable;
    Phrase<> notAFolder;
    Phrase<> invalidPath;
    Phrase<> invalidName;
    Phrase<> alreadyExists;
    Phrase<> intoItself;
    Phrase<> diskFull;
    Phrase<> damaged;
    Phrase<> cancelled;
    Phrase<> noConnection;
    Phrase<> unexpectedReply;
    Phrase<1> windowsError;
};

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
