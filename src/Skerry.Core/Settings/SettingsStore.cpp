#include "SettingsStore.h"

#include <algorithm>

#include <Windows.h>
#include <windows.data.json.h>

#include "Domain/HubGrid.h"
#include "Platform/ProgramLayout.h"
#include "Settings/RenameProfileSettings.h"
#include "Slipway.Core/Platform/Json.h"

namespace skerry
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;
using namespace slipway;

constexpr const wchar_t* ViewModeName = L"viewMode";
constexpr const wchar_t* HiddenMenuEntriesName = L"hiddenMenuEntries";
constexpr const wchar_t* ShownMenuEntriesName = L"shownMenuEntries";
constexpr const wchar_t* QuickMenuEntriesName = L"quickMenuEntries";
constexpr const wchar_t* MenuOrderName = L"menuOrder";
constexpr const wchar_t* MenuGroupsName = L"menuGroups";
constexpr const wchar_t* ForeignMenuEntriesName = L"foreignMenuEntries";
constexpr const wchar_t* IdName = L"id";
constexpr const wchar_t* TargetsName = L"targets";
constexpr const wchar_t* HiddenPartsName = L"hiddenParts";
constexpr const wchar_t* SidebarSectionsName = L"sidebarSections";
constexpr const wchar_t* HiddenCloudFoldersName = L"hiddenCloudFolders";
constexpr const wchar_t* PinnedFoldersName = L"pinnedFolders";
constexpr const wchar_t* FolderNameName = L"name";
constexpr const wchar_t* PathName = L"path";
constexpr const wchar_t* SortKeyName = L"sortBy";
constexpr const wchar_t* DescendingName = L"descending";
constexpr const wchar_t* FolderArrangementsName = L"folderViews";
constexpr const wchar_t* FolderLooksName = L"folderLooks";
constexpr const wchar_t* ColorName = L"color";
constexpr const wchar_t* SymbolName = L"symbol";
constexpr const wchar_t* PlateName = L"symbolPlate";
constexpr const wchar_t* ImageName = L"image";
constexpr const wchar_t* OutlineColorName = L"outlineColor";
constexpr const wchar_t* OutlineWidthName = L"outlineWidth";
constexpr const wchar_t* OpenTabsName = L"openTabs";
constexpr const wchar_t* OpenFoldersName = L"folders";
constexpr const wchar_t* ActiveTabName = L"active";
constexpr const wchar_t* BesideTabName = L"beside";
constexpr const wchar_t* ActiveOnRightName = L"activeOnRight";
constexpr const wchar_t* HubName = L"hub";
constexpr const wchar_t* GroupContentName = L"content";
constexpr const wchar_t* InsideDropName = L"insideDrop";
constexpr const wchar_t* OutsideDropName = L"outsideDrop";
constexpr const wchar_t* KindName = L"kind";
constexpr const wchar_t* ColumnsName = L"columns";
constexpr const wchar_t* RowsName = L"rows";
constexpr const wchar_t* ColumnName = L"column";
constexpr const wchar_t* RowName = L"row";
constexpr const wchar_t* HubPlacementName = L"hubPlacement";
constexpr const wchar_t* HubPagesName = L"hubPages";
constexpr const wchar_t* PageName = L"page";
constexpr const wchar_t* TargetName = L"target";
constexpr const wchar_t* IconName = L"icon";
constexpr const wchar_t* SystemName = L"system";
constexpr const wchar_t* ValuesName = L"values";
constexpr const wchar_t* DisplayName = L"display";
constexpr const wchar_t* IntervalName = L"interval";
constexpr const wchar_t* GraphicsCardName = L"graphicsCard";
constexpr const wchar_t* QuickAccessLayoutName = L"quickAccessLayout";
constexpr std::pair<std::optional<SidebarLayout> Settings::*, const wchar_t*> OptionalLayoutNames[]{
    {&Settings::computerLayout, L"computerLayout"},
    {&Settings::driveLayout, L"driveLayout"},
};

constexpr std::pair<bool Settings::*, const wchar_t*> FlagNames[]{
    {&Settings::remembersArrangements, L"rememberFolderViews"},
    {&Settings::restoresTabs, L"restoreTabs"},
    {&Settings::playsPreviewAtOnce, L"playPreviewAtOnce"},
    {&Settings::startsWithHub, L"startWithHub"},
    {&Settings::loadsWebsiteIcons, L"loadWebsiteIcons"},
    {&Settings::suggestsWebsiteNames, L"suggestWebsiteNames"},
    {&Settings::searchesSubfolders, L"searchSubfolders"},
    {&Settings::searchesContents, L"searchContents"},
    {&Settings::showsHiddenFiles, L"hiddenFiles"},
    {&Settings::tintsColumns, L"tintColumns"},
    {&Settings::arrangesRenameBlocks, L"arrangeRenameBlocks"},
    {&Settings::showsRenameTimes, L"renameTimes"},
    {&Settings::showsEntryLines, L"entryLines"},
    {&Settings::showsDrivesInThisPc, L"drivesInThisPc"},
    {&Settings::showsCloudFolders, L"cloudFolders"},
    {&Settings::showsNetworkDrives, L"networkDrives"},
    {&Settings::placesMenuSeparators, L"placeMenuSeparators"},
};
constexpr std::pair<std::optional<double> Settings::*, const wchar_t*> NumberNames[]{
    {&Settings::tileSize, L"tileSize"},
    {&Settings::rowScale, L"rowScale"},
    {&Settings::rowSpacing, L"rowSpacing"},
    {&Settings::sidebarScale, L"sidebarScale"},
    {&Settings::sidebarTextScale, L"sidebarTextScale"},
    {&Settings::sidebarPadding, L"sidebarPadding"},
    {&Settings::sidebarSpacing, L"sidebarSpacing"},
    {&Settings::sidebarWidth, L"sidebarWidth"},
    {&Settings::computerSectionHeight, L"thisPcHeight"},
    {&Settings::driveSectionHeight, L"drivesHeight"},
    {&Settings::cloudSectionHeight, L"cloudFoldersHeight"},
    {&Settings::hubScale, L"hubScale"},
    {&Settings::previewVolume, L"previewVolume"},
};
constexpr std::pair<SidebarLayout, const wchar_t*> SidebarLayoutNames[]{
    {SidebarLayout::SmallTiles, L"smallTiles"}, {SidebarLayout::Tiles, L"tiles"},
    {SidebarLayout::LargeTiles, L"largeTiles"}, {SidebarLayout::List, L"list"},
    {SidebarLayout::Icons, L"icons"},
};

constexpr std::pair<DropHabit, const wchar_t*> InsideDropNames[]{
    {DropHabit::LikeExplorer, L"likeExplorer"},
    {DropHabit::Move, L"move"},
    {DropHabit::Copy, L"copy"},
};
constexpr std::pair<OutsideDrop, const wchar_t*> OutsideDropNames[]{
    {OutsideDrop::Copy, L"copy"},
    {OutsideDrop::Move, L"move"},
    {OutsideDrop::Ask, L"ask"},
};
constexpr std::pair<ViewMode, const wchar_t*> ViewModeNames[]{
    {ViewMode::Tiles, L"tiles"},
    {ViewMode::List, L"list"},
    {ViewMode::Details, L"details"},
};

constexpr std::pair<slipway::SortKey, const wchar_t*> SortKeyNames[]{
    {slipway::SortKey::Name, L"name"},
    {slipway::SortKey::Modified, L"modified"},
    {slipway::SortKey::Type, L"type"},
    {slipway::SortKey::Size, L"size"},
};
constexpr std::pair<HubItemKind, const wchar_t*> HubItemKindNames[]{
    {HubItemKind::File, L"file"},       {HubItemKind::Folder, L"folder"}, {HubItemKind::Website, L"website"},
    {HubItemKind::Heading, L"heading"}, {HubItemKind::Note, L"note"},     {HubItemKind::Clock, L"clock"},
    {HubItemKind::Drives, L"drives"},   {HubItemKind::Recent, L"recent"}, {HubItemKind::System, L"system"},
    {HubItemKind::Group, L"group"},
};
constexpr std::pair<SystemValue, const wchar_t*> SystemValueNames[]{
    {SystemValue::Processor, L"processor"},
    {SystemValue::Memory, L"memory"},
    {SystemValue::Graphics, L"graphics"},
    {SystemValue::GraphicsMemory, L"graphicsMemory"},
    {SystemValue::GraphicsTemperature, L"graphicsTemperature"},
    {SystemValue::Network, L"network"},
};
constexpr std::pair<SystemDisplay, const wchar_t*> SystemDisplayNames[]{
    {SystemDisplay::Bars, L"bars"},
    {SystemDisplay::Curves, L"curves"},
    {SystemDisplay::Numbers, L"numbers"},
};
constexpr std::pair<bool SystemOptions::*, const wchar_t*> SystemFlagNames[]{
    {&SystemOptions::hasTitle, L"title"},
    {&SystemOptions::usesBits, L"bits"},
    {&SystemOptions::usesFahrenheit, L"fahrenheit"},
};
constexpr std::pair<HubPlacement, const wchar_t*> HubPlacementNames[]{
    {HubPlacement::InOrder, L"inOrder"},
    {HubPlacement::Free, L"free"},
};

// Empty if the list was never saved. An empty list is a choice of the user.
std::optional<std::vector<PinnedFolder>> ReadFolders(IJsonObject* object)
{
    if (!HasEntry(object, PinnedFoldersName))
    {
        return std::nullopt;
    }
    std::vector<PinnedFolder> folders;
    for (const JsonObject& entry : ReadObjects(object, PinnedFoldersName))
    {
        PinnedFolder folder{ReadText(entry.get(), FolderNameName), ReadText(entry.get(), PathName)};
        if (!folder.path.empty())
        {
            folders.push_back(std::move(folder));
        }
    }
    return folders;
}

void WriteFolders(IJsonObject* object, const std::vector<PinnedFolder>& folders)
{
    WriteObjects(object, PinnedFoldersName, folders, [](IJsonObject* entry, const PinnedFolder& folder) {
        WriteText(entry, FolderNameName, folder.name);
        WriteText(entry, PathName, folder.path);
    });
}

FolderArrangement ReadArrangement(IJsonObject* object)
{
    FolderArrangement arrangement;
    ReadChoice(object, ViewModeName, ViewModeNames, arrangement.mode);
    ReadChoice(object, SortKeyName, SortKeyNames, arrangement.order.key);
    arrangement.order.isDescending = ReadFlag(object, DescendingName).value_or(false);
    return arrangement;
}

void WriteArrangement(IJsonObject* object, const FolderArrangement& arrangement)
{
    WriteChoice(object, ViewModeName, ViewModeNames, arrangement.mode);
    WriteChoice(object, SortKeyName, SortKeyNames, arrangement.order.key);
    WriteFlag(object, DescendingName, arrangement.order.isDescending);
}

// The number of an entry in a list. Empty if it is missing or not one of count entries.
std::optional<size_t> ReadIndex(IJsonObject* object, const wchar_t* name, size_t count)
{
    const auto number = ReadNumber(object, name);
    return number && *number >= 0 && *number < static_cast<double>(count)
               ? std::optional{static_cast<size_t>(*number)}
               : std::nullopt;
}

OpenTabs ReadOpenTabs(IJsonObject* object)
{
    const JsonObject entry = ReadChild(object, OpenTabsName);
    if (!entry)
    {
        return {};
    }
    OpenTabs tabs;
    tabs.folders = ReadTexts(entry.get(), OpenFoldersName);
    tabs.active = ReadIndex(entry.get(), ActiveTabName, tabs.folders.size()).value_or(0);
    tabs.beside = ReadIndex(entry.get(), BesideTabName, tabs.folders.size());
    tabs.isActiveOnRight = ReadFlag(entry.get(), ActiveOnRightName).value_or(false);
    if (tabs.beside == tabs.active)
    {
        tabs.beside.reset();
    }
    return tabs;
}

void WriteOpenTabs(IJsonObject* object, const OpenTabs& tabs)
{
    const JsonObject entry = CreateJsonObject();
    WriteTexts(entry.get(), OpenFoldersName, tabs.folders);
    WriteNumber(entry.get(), ActiveTabName, static_cast<double>(tabs.active));
    if (tabs.beside)
    {
        WriteNumber(entry.get(), BesideTabName, static_cast<double>(*tabs.beside));
        WriteFlag(entry.get(), ActiveOnRightName, tabs.isActiveOnRight);
    }
    WriteChild(object, OpenTabsName, entry);
}

PathMap<FolderArrangement> ReadArrangements(IJsonObject* object)
{
    PathMap<FolderArrangement> arrangements;
    for (const JsonObject& entry : ReadObjects(object, FolderArrangementsName))
    {
        if (std::wstring path = ReadText(entry.get(), PathName); !path.empty())
        {
            arrangements.emplace(std::move(path), ReadArrangement(entry.get()));
        }
    }
    return arrangements;
}

PathMap<FolderLook> ReadLooks(IJsonObject* object)
{
    PathMap<FolderLook> looks;
    for (const JsonObject& entry : ReadObjects(object, FolderLooksName))
    {
        FolderLook look{.color = ReadColor(entry.get(), ColorName),
                        .symbol = ReadText(entry.get(), SymbolName),
                        .hasPlate = ReadFlag(entry.get(), PlateName).value_or(true),
                        .image = ReadText(entry.get(), ImageName)};
        if (const auto outlineColor = ReadColor(entry.get(), OutlineColorName))
        {
            look.outline = IconOutline{*outlineColor};
            look.outline->width =
                slipway::ReadNumber(entry.get(), OutlineWidthName).value_or(look.outline->width);
        }
        if (std::wstring path = ReadText(entry.get(), PathName); !path.empty() && look != FolderLook{})
        {
            looks.emplace(std::move(path), std::move(look));
        }
    }
    return looks;
}

void WriteLooks(IJsonObject* object, const PathMap<FolderLook>& looks)
{
    WriteObjects(object, FolderLooksName, looks, [](IJsonObject* entry, const auto& folder) {
        const auto& [path, look] = folder;
        WriteText(entry, PathName, path);
        if (look.color)
        {
            WriteColor(entry, ColorName, *look.color);
        }
        if (!look.symbol.empty())
        {
            WriteText(entry, SymbolName, look.symbol);
            WriteFlag(entry, PlateName, look.hasPlate);
        }
        if (!look.image.empty())
        {
            WriteText(entry, ImageName, look.image);
        }
        if (look.outline)
        {
            WriteColor(entry, OutlineColorName, look.outline->color);
            slipway::WriteNumber(entry, OutlineWidthName, look.outline->width);
        }
    });
}

SystemOptions ReadSystemOptions(IJsonObject* object)
{
    SystemOptions options;
    const JsonObject entry = ReadChild(object, SystemName);
    if (!entry)
    {
        return options;
    }
    if (HasEntry(entry.get(), ValuesName))
    {
        options.values.clear();
        for (const std::wstring& name : ReadTexts(entry.get(), ValuesName))
        {
            for (const auto& [value, valueName] : SystemValueNames)
            {
                if (name == valueName && std::ranges::find(options.values, value) == options.values.end())
                {
                    options.values.push_back(value);
                }
            }
        }
    }
    ReadChoice(entry.get(), DisplayName, SystemDisplayNames, options.display);
    options.interval = std::clamp(ReadNumber(entry.get(), IntervalName).value_or(options.interval),
                                  SystemOptions::Fastest, SystemOptions::Slowest);
    for (const auto& [flag, name] : SystemFlagNames)
    {
        options.*flag = ReadFlag(entry.get(), name).value_or(options.*flag);
    }
    options.graphicsCard = ReadText(entry.get(), GraphicsCardName);
    return options;
}

void WriteSystemOptions(IJsonObject* object, const SystemOptions& options)
{
    const JsonObject entry = CreateJsonObject();
    std::vector<std::wstring> values;
    for (const SystemValue value : options.values)
    {
        values.emplace_back(
            std::ranges::find(SystemValueNames, value, &std::pair<SystemValue, const wchar_t*>::first)
                ->second);
    }
    WriteTexts(entry.get(), ValuesName, values);
    WriteChoice(entry.get(), DisplayName, SystemDisplayNames, options.display);
    WriteNumber(entry.get(), IntervalName, options.interval);
    for (const auto& [flag, name] : SystemFlagNames)
    {
        WriteFlag(entry.get(), name, options.*flag);
    }
    WriteText(entry.get(), GraphicsCardName, options.graphicsCard);
    WriteChild(object, SystemName, entry);
}

// Without the content of a group. Empty if the kind is from a newer version of Skerry.
std::optional<HubItem> ReadHubItem(const JsonObject& entry)
{
    const std::wstring kind = ReadText(entry.get(), KindName);
    if (std::ranges::find(HubItemKindNames, kind, &std::pair<HubItemKind, const wchar_t*>::second) ==
        std::end(HubItemKindNames))
    {
        return std::nullopt;
    }
    HubItem item{.name = ReadText(entry.get(), FolderNameName),
                 .target = ReadText(entry.get(), TargetName),
                 .icon = ReadText(entry.get(), IconName)};
    ReadChoice(entry.get(), KindName, HubItemKindNames, item.kind);
    const auto number = [&](const wchar_t* name) { return ReadIndex(entry.get(), name, LastHubRow + 1); };
    const auto columns = number(ColumnsName);
    const auto rows = number(RowsName);
    item.span =
        PermittedSpan(item.kind, {static_cast<int>(columns.value_or(1)), static_cast<int>(rows.value_or(1))});
    // Older versions of Skerry only knew three sizes.
    const std::wstring size = ReadText(entry.get(), L"size");
    if (!columns && !size.empty())
    {
        item.span = PermittedSpan(item.kind, {size == L"small" ? 1 : 2, size == L"large" ? 2 : 1});
    }
    const auto column = number(ColumnName);
    const auto row = number(RowName);
    if (column && row)
    {
        item.place = HubPlace{static_cast<int>(*column), static_cast<int>(*row)};
    }
    item.page = static_cast<int>(ReadIndex(entry.get(), PageName, MostHubPages).value_or(0));
    if (item.kind == HubItemKind::System)
    {
        item.system = ReadSystemOptions(entry.get());
    }
    return item;
}

// Empty if the hub was never opened. A hub without tiles is a choice of the user.
std::optional<std::vector<HubItem>> ReadHub(IJsonObject* object)
{
    if (!HasEntry(object, HubName))
    {
        return std::nullopt;
    }
    std::vector<HubItem> items;
    for (const JsonObject& entry : ReadObjects(object, HubName))
    {
        auto item = ReadHubItem(entry);
        if (!item)
        {
            continue;
        }
        if (item->kind == HubItemKind::Group)
        {
            for (const JsonObject& inside : ReadObjects(entry.get(), GroupContentName))
            {
                if (auto child = ReadHubItem(inside); child && CanBeInGroup(child->kind))
                {
                    item->content.push_back(std::move(*child));
                }
            }
        }
        items.push_back(std::move(*item));
    }
    return items;
}

void WriteHubItem(IJsonObject* entry, const HubItem& item)
{
    WriteChoice(entry, KindName, HubItemKindNames, item.kind);
    WriteNumber(entry, ColumnsName, item.span.columns);
    WriteNumber(entry, RowsName, item.span.rows);
    if (item.place)
    {
        WriteNumber(entry, ColumnName, item.place->column);
        WriteNumber(entry, RowName, item.place->row);
    }
    WriteNumber(entry, PageName, item.page);
    WriteText(entry, FolderNameName, item.name);
    WriteText(entry, TargetName, item.target);
    WriteText(entry, IconName, item.icon);
    if (item.kind == HubItemKind::System)
    {
        WriteSystemOptions(entry, item.system);
    }
    if (item.kind == HubItemKind::Group)
    {
        WriteObjects(entry, GroupContentName, item.content, WriteHubItem);
    }
}

// Every setting that has a value.
JsonObject CreateEntries(const Settings& settings)
{
    const JsonObject object = CreateJsonObject();
    WriteSettings(object.get(), settings.shared);
    WriteArrangement(object.get(), settings.arrangement);
    WriteObjects(object.get(), FolderArrangementsName, settings.folderArrangements,
                 [](IJsonObject* entry, const auto& folder) {
                     WriteText(entry, PathName, folder.first);
                     WriteArrangement(entry, folder.second);
                 });
    WriteLooks(object.get(), settings.folderLooks);
    WriteOpenTabs(object.get(), settings.openTabs);
    WriteChoice(object.get(), InsideDropName, InsideDropNames, settings.insideDrop);
    WriteChoice(object.get(), OutsideDropName, OutsideDropNames, settings.outsideDrop);
    if (settings.hub)
    {
        WriteObjects(object.get(), HubName, *settings.hub, WriteHubItem);
    }
    WriteNumber(object.get(), HubPagesName, static_cast<double>(settings.hubPages));
    for (const auto& [number, name] : NumberNames)
    {
        if (settings.*number)
        {
            WriteNumber(object.get(), name, *(settings.*number));
        }
    }
    for (const auto& [flag, name] : FlagNames)
    {
        WriteFlag(object.get(), name, settings.*flag);
    }
    WriteChoice(object.get(), HubPlacementName, HubPlacementNames, settings.hubPlacement);
    WriteTexts(object.get(), HiddenMenuEntriesName, settings.hiddenMenuEntries);
    WriteTexts(object.get(), ShownMenuEntriesName, settings.shownMenuEntries);
    WriteTexts(object.get(), QuickMenuEntriesName, settings.quickMenuEntries);
    WriteTexts(object.get(), MenuOrderName, settings.menuOrder);
    WriteObjects(object.get(), MenuGroupsName, settings.menuGroups,
                 [](IJsonObject* value, const MenuGroup& group) {
                     WriteText(value, IdName, group.id);
                     WriteText(value, FolderNameName, group.name);
                 });
    WriteObjects(object.get(), ForeignMenuEntriesName, settings.foreignMenuEntries,
                 [](IJsonObject* value, const KnownMenuEntry& entry) {
                     WriteText(value, IdName, entry.id);
                     WriteText(value, FolderNameName, entry.name);
                     WriteTexts(value, TargetsName, entry.targets);
                 });
    WriteRenameProfiles(object.get(), settings.renameProfiles);
    WriteTexts(object.get(), HiddenPartsName, settings.hiddenParts);
    WriteTexts(object.get(), SidebarSectionsName, settings.sidebarSections);
    WriteTexts(object.get(), HiddenCloudFoldersName, settings.hiddenCloudFolders);
    if (settings.pinnedFolders)
    {
        WriteFolders(object.get(), *settings.pinnedFolders);
    }
    WriteChoice(object.get(), QuickAccessLayoutName, SidebarLayoutNames, settings.quickAccessLayout);
    for (const auto& [layout, name] : OptionalLayoutNames)
    {
        if (settings.*layout)
        {
            WriteChoice(object.get(), name, SidebarLayoutNames, *(settings.*layout));
        }
    }
    return object;
}

} // namespace

Settings Settings::AtFirstStart()
{
    Settings settings;
    settings.shared.appearance = slipway::Appearance::Dark;
    settings.shared.backgroundImage = L"shipped:Deep Waves.jpg";
    settings.shared.backgroundArea = slipway::ImageArea::Content;
    settings.shared.isFirstStart = true;
    settings.hiddenParts = {L"bulkRenameButton", L"viewButton"};
    return settings;
}

SettingsStore::SettingsStore(std::filesystem::path file) : m_file{std::move(file), Identity} {}

slipway::Result<Settings> SettingsStore::Load() const
{
    const slipway::Result<slipway::JsonObject> object = m_file.Load();
    if (!object.HasValue())
    {
        return object.Error();
    }
    if (!object.Value())
    {
        return Settings::AtFirstStart();
    }
    Settings settings;
    IJsonObject* const values = object.Value().get();
    slipway::ReadSettings(values, settings.shared);
    settings.arrangement = ReadArrangement(values);
    settings.folderArrangements = ReadArrangements(values);
    settings.folderLooks = ReadLooks(values);
    settings.openTabs = ReadOpenTabs(values);
    ReadChoice(values, InsideDropName, InsideDropNames, settings.insideDrop);
    ReadChoice(values, OutsideDropName, OutsideDropNames, settings.outsideDrop);
    settings.hub = ReadHub(values);
    settings.hubPages = std::max<size_t>(1, ReadIndex(values, HubPagesName, MostHubPages + 1).value_or(1));
    ReadChoice(values, HubPlacementName, HubPlacementNames, settings.hubPlacement);
    for (const auto& [flag, name] : FlagNames)
    {
        settings.*flag = slipway::ReadFlag(values, name).value_or(settings.*flag);
    }
    for (const auto& [number, name] : NumberNames)
    {
        settings.*number = slipway::ReadNumber(values, name);
    }
    settings.hiddenMenuEntries = slipway::ReadTexts(values, HiddenMenuEntriesName);
    settings.shownMenuEntries = slipway::ReadTexts(values, ShownMenuEntriesName);
    // Without any, the row of icons is empty, so that is different from settings that know nothing of it.
    if (slipway::HasEntry(values, QuickMenuEntriesName))
    {
        settings.quickMenuEntries = slipway::ReadTexts(values, QuickMenuEntriesName);
    }
    settings.menuOrder = slipway::ReadTexts(values, MenuOrderName);
    for (const slipway::JsonObject& group : slipway::ReadObjects(values, MenuGroupsName))
    {
        settings.menuGroups.push_back(
            {slipway::ReadText(group.get(), IdName), slipway::ReadText(group.get(), FolderNameName)});
    }
    for (const slipway::JsonObject& entry : slipway::ReadObjects(values, ForeignMenuEntriesName))
    {
        KnownMenuEntry known{slipway::ReadText(entry.get(), IdName),
                             slipway::ReadText(entry.get(), FolderNameName),
                             slipway::ReadTexts(entry.get(), TargetsName)};
        if (!known.id.empty() && !known.name.empty())
        {
            settings.foreignMenuEntries.push_back(std::move(known));
        }
    }
    settings.renameProfiles = ReadRenameProfiles(values);
    settings.hiddenParts = slipway::ReadTexts(values, HiddenPartsName);
    settings.sidebarSections = slipway::ReadTexts(values, SidebarSectionsName);
    settings.hiddenCloudFolders = slipway::ReadTexts(values, HiddenCloudFoldersName);
    settings.pinnedFolders = ReadFolders(values);
    ReadChoice(values, QuickAccessLayoutName, SidebarLayoutNames, settings.quickAccessLayout);
    for (const auto& [layout, name] : OptionalLayoutNames)
    {
        if (HasEntry(values, name))
        {
            SidebarLayout chosen{SidebarLayout::Tiles};
            ReadChoice(values, name, SidebarLayoutNames, chosen);
            settings.*layout = chosen;
        }
    }
    return settings;
}

std::optional<slipway::FileError> SettingsStore::Save(const Settings& settings,
                                                      const Settings* previous) const
{
    std::vector<const wchar_t*> optionalNames = slipway::OptionalSettingNames();
    for (const auto& [number, name] : NumberNames)
    {
        optionalNames.push_back(name);
    }
    return m_file.Save(CreateEntries(settings), previous ? CreateEntries(*previous) : nullptr, optionalNames);
}

} // namespace skerry
