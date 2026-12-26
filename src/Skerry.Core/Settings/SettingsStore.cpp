#include "SettingsStore.h"

#include <algorithm>
#include <format>
#include <map>

#include <Windows.h>
#include <roapi.h>
#include <windows.data.json.h>
#include <wrl/wrappers/corewrappers.h>
#include <wil/com.h>
#include <wil/filesystem.h>
#include <wil/result.h>
#include <wil/safecast.h>
#include <wil/winrt.h>

#include "Domain/HubGrid.h"
#include "Platform/Json.h"
#include "Platform/Utf8.h"

namespace skerry
{

namespace
{

using namespace ABI::Windows::Data::Json;
using ABI::Windows::Foundation::Collections::IMap;
using ABI::Windows::Foundation::Collections::IVector;
using Microsoft::WRL::Wrappers::HStringReference;

constexpr const wchar_t* LanguageName = L"language";
constexpr const wchar_t* ColorStyleName = L"colorStyle";
constexpr const wchar_t* ThemeName = L"theme";
constexpr const wchar_t* AppearanceName = L"appearance";
constexpr const wchar_t* ViewModeName = L"viewMode";
constexpr const wchar_t* HiddenMenuEntriesName = L"hiddenMenuEntries";
constexpr const wchar_t* MenuOrderName = L"menuOrder";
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
constexpr const wchar_t* ImageName = L"image";
constexpr const wchar_t* OpenTabsName = L"openTabs";
constexpr const wchar_t* OpenFoldersName = L"folders";
constexpr const wchar_t* ActiveTabName = L"active";
constexpr const wchar_t* BesideTabName = L"beside";
constexpr const wchar_t* ActiveOnRightName = L"activeOnRight";
constexpr const wchar_t* HubName = L"hub";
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
constexpr const wchar_t* QuickAccessLayoutName = L"quickAccessLayout";
constexpr const wchar_t* CollapsedSectionsName = L"collapsedSections";
constexpr const wchar_t* ExpandedSectionsName = L"expandedSections";
constexpr const wchar_t* CustomDarkColorsName = L"customDarkColors";
constexpr const wchar_t* CustomLightColorsName = L"customLightColors";
constexpr const wchar_t* SecondColorName = L"second";
constexpr const wchar_t* BackgroundImageName = L"backgroundImage";
constexpr const wchar_t* BackgroundAreaName = L"backgroundArea";

constexpr std::pair<bool Settings::*, const wchar_t*> FlagNames[]{
    {&Settings::usesRandomColorStyle, L"randomColorStyle"},
    {&Settings::remembersArrangements, L"rememberFolderViews"},
    {&Settings::restoresTabs, L"restoreTabs"},
    {&Settings::playsPreviewAtOnce, L"playPreviewAtOnce"},
    {&Settings::startsWithHub, L"startWithHub"},
    {&Settings::loadsWebsiteIcons, L"loadWebsiteIcons"},
    {&Settings::suggestsWebsiteNames, L"suggestWebsiteNames"},
    {&Settings::searchesSubfolders, L"searchSubfolders"},
    {&Settings::showsDrivesInThisPc, L"drivesInThisPc"},
    {&Settings::showsCloudFolders, L"cloudFolders"},
    {&Settings::showsNetworkDrives, L"networkDrives"},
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
    {&Settings::scrollSpeed, L"scrollSpeed"},
    {&Settings::splitShare, L"splitShare"},
    {&Settings::backgroundOpacity, L"backgroundOpacity"},
    {&Settings::glassClarity, L"glassClarity"},
    {&Settings::glassBlur, L"glassBlur"},
    {&Settings::previewVolume, L"previewVolume"},
};
constexpr std::pair<uint32_t CustomColors::*, const wchar_t*> CustomColorNames[]{
    {&CustomColors::primary, L"primary"},
    {&CustomColors::background, L"secondary"},
    {&CustomColors::text, L"text"},
    {&CustomColors::subtext, L"subtext"},
};
constexpr std::pair<QuickAccessLayout, const wchar_t*> QuickAccessLayoutNames[]{
    {QuickAccessLayout::SmallTiles, L"smallTiles"}, {QuickAccessLayout::Tiles, L"tiles"},
    {QuickAccessLayout::LargeTiles, L"largeTiles"}, {QuickAccessLayout::List, L"list"},
    {QuickAccessLayout::Icons, L"icons"},
};

constexpr std::pair<OutsideDrop, const wchar_t*> OutsideDropNames[]{
    {OutsideDrop::Copy, L"copy"},
    {OutsideDrop::Move, L"move"},
    {OutsideDrop::Ask, L"ask"},
};
constexpr std::pair<Appearance, const wchar_t*> AppearanceNames[]{
    {Appearance::System, L"system"},
    {Appearance::Light, L"light"},
    {Appearance::Dark, L"dark"},
};
constexpr std::pair<ViewMode, const wchar_t*> ViewModeNames[]{
    {ViewMode::Tiles, L"tiles"},
    {ViewMode::List, L"list"},
    {ViewMode::Details, L"details"},
};

constexpr std::pair<SortKey, const wchar_t*> SortKeyNames[]{
    {SortKey::Name, L"name"},
    {SortKey::Modified, L"modified"},
    {SortKey::Type, L"type"},
    {SortKey::Size, L"size"},
};
constexpr std::pair<HubItemKind, const wchar_t*> HubItemKindNames[]{
    {HubItemKind::File, L"file"},       {HubItemKind::Folder, L"folder"}, {HubItemKind::Website, L"website"},
    {HubItemKind::Heading, L"heading"}, {HubItemKind::Note, L"note"},     {HubItemKind::Clock, L"clock"},
    {HubItemKind::Drives, L"drives"},   {HubItemKind::Recent, L"recent"},
};
constexpr std::pair<HubPlacement, const wchar_t*> HubPlacementNames[]{
    {HubPlacement::InOrder, L"inOrder"},
    {HubPlacement::Free, L"free"},
};
constexpr std::pair<ImageArea, const wchar_t*> ImageAreaNames[]{
    {ImageArea::Window, L"window"},
    {ImageArea::Content, L"content"},
};

// The whole content of the file. Null if the file does not exist.
Result<wil::com_ptr<IJsonObject>> ReadObject(const std::filesystem::path& path)
{
    const wil::unique_hfile file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!file)
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        {
            return wil::com_ptr<IJsonObject>{};
        }
        return FileError::FromWin32(error, path);
    }
    LARGE_INTEGER size{};
    THROW_IF_WIN32_BOOL_FALSE(GetFileSizeEx(file.get(), &size));
    std::string bytes(wil::safe_cast<size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    if (!ReadFile(file.get(), bytes.data(), wil::safe_cast<DWORD>(bytes.size()), &read, nullptr))
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    bytes.resize(read);

    if (auto object = ParseJsonObject(bytes))
    {
        return object;
    }
    return FileError::FromWin32(ERROR_FILE_CORRUPT, path);
}

// Keeps value if the file contains none of the names.
template <typename Value, size_t Count>
void ReadChoice(IJsonObject* object, const wchar_t* name,
                const std::pair<Value, const wchar_t*> (&names)[Count], Value& value)
{
    const std::wstring text = ReadText(object, name);
    for (const auto& [candidate, candidateName] : names)
    {
        if (text == candidateName)
        {
            value = candidate;
        }
    }
}

JsonObject CreateObject()
{
    return wil::ActivateInstance<IJsonObject>(RuntimeClass_Windows_Data_Json_JsonObject);
}

wil::com_ptr<IJsonValue> CreateText(const wchar_t* text)
{
    const auto values =
        wil::GetActivationFactory<IJsonValueStatics>(RuntimeClass_Windows_Data_Json_JsonValue);
    wil::com_ptr<IJsonValue> value;
    THROW_IF_FAILED(values->CreateStringValue(HStringReference{text}.Get(), &value));
    return value;
}

void Write(IJsonObject* object, const wchar_t* name, IJsonValue* value)
{
    THROW_IF_FAILED(object->SetNamedValue(HStringReference{name}.Get(), value));
}

void WriteNumber(IJsonObject* object, const wchar_t* name, double number)
{
    const auto values =
        wil::GetActivationFactory<IJsonValueStatics>(RuntimeClass_Windows_Data_Json_JsonValue);
    wil::com_ptr<IJsonValue> value;
    THROW_IF_FAILED(values->CreateNumberValue(number, &value));
    Write(object, name, value.get());
}

void WriteFlag(IJsonObject* object, const wchar_t* name, bool flag)
{
    const auto values =
        wil::GetActivationFactory<IJsonValueStatics>(RuntimeClass_Windows_Data_Json_JsonValue);
    wil::com_ptr<IJsonValue> value;
    THROW_IF_FAILED(values->CreateBooleanValue(flag, &value));
    Write(object, name, value.get());
}

void WriteTexts(IJsonObject* object, const wchar_t* name, const std::vector<std::wstring>& texts)
{
    const auto array = wil::ActivateInstance<IJsonArray>(RuntimeClass_Windows_Data_Json_JsonArray);
    const auto entries = array.query<IVector<IJsonValue*>>();
    for (const std::wstring& text : texts)
    {
        THROW_IF_FAILED(entries->Append(CreateText(text.c_str()).get()));
    }
    Write(object, name, array.query<IJsonValue>().get());
}

bool HasEntry(IJsonObject* object, const wchar_t* name)
{
    boolean exists = false;
    wil::com_ptr<IMap<HSTRING, IJsonValue*>> entries;
    THROW_IF_FAILED(object->QueryInterface(IID_PPV_ARGS(&entries)));
    THROW_IF_FAILED(entries->HasKey(HStringReference{name}.Get(), &exists));
    return exists;
}

// Otherwise the old value would come back at the next start.
void RemoveEntry(IJsonObject* object, const wchar_t* name)
{
    if (HasEntry(object, name))
    {
        wil::com_ptr<IMap<HSTRING, IJsonValue*>> entries;
        THROW_IF_FAILED(object->QueryInterface(IID_PPV_ARGS(&entries)));
        THROW_IF_FAILED(entries->Remove(HStringReference{name}.Get()));
    }
}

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

template <typename Value, size_t Count>
void WriteChoice(IJsonObject* object, const wchar_t* name,
                 const std::pair<Value, const wchar_t*> (&names)[Count], Value value)
{
    for (const auto& [candidate, candidateName] : names)
    {
        if (value == candidate)
        {
            Write(object, name, CreateText(candidateName).get());
        }
    }
}

// write fills one object for every entry.
template <typename Entries, typename WriteEntry>
void WriteObjects(IJsonObject* object, const wchar_t* name, const Entries& entries, WriteEntry write)
{
    const auto array = wil::ActivateInstance<IJsonArray>(RuntimeClass_Windows_Data_Json_JsonArray);
    const auto values = array.query<IVector<IJsonValue*>>();
    for (const auto& entry : entries)
    {
        const JsonObject value = CreateObject();
        write(value.get(), entry);
        THROW_IF_FAILED(values->Append(value.query<IJsonValue>().get()));
    }
    Write(object, name, array.query<IJsonValue>().get());
}

void WriteText(IJsonObject* object, const wchar_t* name, const std::wstring& text)
{
    Write(object, name, CreateText(text.c_str()).get());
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

// Empty if it is missing or not written like #3A9BF5.
std::optional<uint32_t> ReadColor(IJsonObject* object, const wchar_t* name)
{
    const std::wstring text = ReadText(object, name);
    if (text.size() != 7 || text.front() != L'#' ||
        text.find_first_not_of(L"0123456789abcdefABCDEF", 1) != std::wstring::npos)
    {
        return std::nullopt;
    }
    return std::stoul(text.substr(1), nullptr, 16);
}

void WriteColor(IJsonObject* object, const wchar_t* name, uint32_t color)
{
    WriteText(object, name, std::format(L"#{:06X}", color));
}

// Empty if one of the colors is missing.
std::optional<CustomColors> ReadColors(IJsonObject* object, const wchar_t* name)
{
    const JsonObject entry = ReadChild(object, name);
    if (!entry)
    {
        return std::nullopt;
    }
    CustomColors colors;
    for (const auto& [color, colorName] : CustomColorNames)
    {
        const auto value = ReadColor(entry.get(), colorName);
        if (!value)
        {
            return std::nullopt;
        }
        colors.*color = *value;
    }
    colors.second = ReadColor(entry.get(), SecondColorName);
    return colors;
}

void WriteColors(IJsonObject* object, const wchar_t* name, const CustomColors& colors)
{
    const JsonObject entry = CreateObject();
    for (const auto& [color, colorName] : CustomColorNames)
    {
        WriteColor(entry.get(), colorName, colors.*color);
    }
    if (colors.second)
    {
        WriteColor(entry.get(), SecondColorName, *colors.second);
    }
    Write(object, name, entry.query<IJsonValue>().get());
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
    const JsonObject entry = CreateObject();
    WriteTexts(entry.get(), OpenFoldersName, tabs.folders);
    WriteNumber(entry.get(), ActiveTabName, static_cast<double>(tabs.active));
    if (tabs.beside)
    {
        WriteNumber(entry.get(), BesideTabName, static_cast<double>(*tabs.beside));
        WriteFlag(entry.get(), ActiveOnRightName, tabs.isActiveOnRight);
    }
    Write(object, OpenTabsName, entry.query<IJsonValue>().get());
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
        FolderLook look{ReadColor(entry.get(), ColorName), ReadText(entry.get(), SymbolName),
                        ReadText(entry.get(), ImageName)};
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
        }
        if (!look.image.empty())
        {
            WriteText(entry, ImageName, look.image);
        }
    });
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
        const std::wstring kind = ReadText(entry.get(), KindName);
        // From a newer version of Skerry.
        if (std::ranges::find(HubItemKindNames, kind, &std::pair<HubItemKind, const wchar_t*>::second) ==
            std::end(HubItemKindNames))
        {
            continue;
        }
        HubItem item{.name = ReadText(entry.get(), FolderNameName),
                     .target = ReadText(entry.get(), TargetName),
                     .icon = ReadText(entry.get(), IconName)};
        ReadChoice(entry.get(), KindName, HubItemKindNames, item.kind);
        const auto number = [&](const wchar_t* name) { return ReadIndex(entry.get(), name, LastHubRow + 1); };
        const auto columns = number(ColumnsName);
        const auto rows = number(RowsName);
        item.span = PermittedSpan(
            item.kind, {static_cast<int>(columns.value_or(1)), static_cast<int>(rows.value_or(1))});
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
        items.push_back(std::move(item));
    }
    return items;
}

void WriteHub(IJsonObject* object, const std::vector<HubItem>& items)
{
    WriteObjects(object, HubName, items, [](IJsonObject* entry, const HubItem& item) {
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
    });
}

// Every setting that has a value.
JsonObject CreateEntries(const Settings& settings)
{
    const JsonObject object = CreateObject();
    Write(object.get(), LanguageName, CreateText(settings.language.c_str()).get());
    Write(object.get(), ColorStyleName, CreateText(settings.colorStyle.c_str()).get());
    Write(object.get(), ThemeName, CreateText(settings.theme.c_str()).get());
    WriteChoice(object.get(), AppearanceName, AppearanceNames, settings.appearance);
    WriteArrangement(object.get(), settings.arrangement);
    WriteObjects(object.get(), FolderArrangementsName, settings.folderArrangements,
                 [](IJsonObject* entry, const auto& folder) {
                     WriteText(entry, PathName, folder.first);
                     WriteArrangement(entry, folder.second);
                 });
    WriteLooks(object.get(), settings.folderLooks);
    WriteOpenTabs(object.get(), settings.openTabs);
    WriteChoice(object.get(), OutsideDropName, OutsideDropNames, settings.outsideDrop);
    if (settings.hub)
    {
        WriteHub(object.get(), *settings.hub);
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
    WriteTexts(object.get(), MenuOrderName, settings.menuOrder);
    WriteObjects(object.get(), ForeignMenuEntriesName, settings.foreignMenuEntries,
                 [](IJsonObject* value, const KnownMenuEntry& entry) {
                     WriteText(value, IdName, entry.id);
                     WriteText(value, FolderNameName, entry.name);
                     WriteTexts(value, TargetsName, entry.targets);
                 });
    WriteTexts(object.get(), HiddenPartsName, settings.hiddenParts);
    WriteTexts(object.get(), SidebarSectionsName, settings.sidebarSections);
    WriteTexts(object.get(), HiddenCloudFoldersName, settings.hiddenCloudFolders);
    if (settings.pinnedFolders)
    {
        WriteFolders(object.get(), *settings.pinnedFolders);
    }
    WriteChoice(object.get(), QuickAccessLayoutName, QuickAccessLayoutNames, settings.quickAccessLayout);
    WriteTexts(object.get(), CollapsedSectionsName, settings.collapsedSections);
    WriteTexts(object.get(), ExpandedSectionsName, settings.expandedSections);
    if (settings.customDarkColors)
    {
        WriteColors(object.get(), CustomDarkColorsName, *settings.customDarkColors);
    }
    if (settings.customLightColors)
    {
        WriteColors(object.get(), CustomLightColorsName, *settings.customLightColors);
    }
    WriteText(object.get(), BackgroundImageName, settings.backgroundImage);
    WriteChoice(object.get(), BackgroundAreaName, ImageAreaNames, settings.backgroundArea);
    return object;
}

std::wstring ToText(IJsonValue* value)
{
    wil::unique_hstring text;
    THROW_IF_FAILED(value->Stringify(&text));
    return WindowsGetStringRawBuffer(text.get(), nullptr);
}

std::map<std::wstring, wil::com_ptr<IJsonValue>> ListEntries(IJsonObject* object)
{
    using ABI::Windows::Foundation::Collections::IIterable;
    using ABI::Windows::Foundation::Collections::IIterator;
    using ABI::Windows::Foundation::Collections::IKeyValuePair;

    wil::com_ptr<IIterable<IKeyValuePair<HSTRING, IJsonValue*>*>> entries;
    THROW_IF_FAILED(object->QueryInterface(IID_PPV_ARGS(&entries)));
    wil::com_ptr<IIterator<IKeyValuePair<HSTRING, IJsonValue*>*>> position;
    THROW_IF_FAILED(entries->First(&position));
    std::map<std::wstring, wil::com_ptr<IJsonValue>> result;
    boolean hasMore = false;
    THROW_IF_FAILED(position->get_HasCurrent(&hasMore));
    while (hasMore)
    {
        wil::com_ptr<IKeyValuePair<HSTRING, IJsonValue*>> entry;
        THROW_IF_FAILED(position->get_Current(&entry));
        wil::unique_hstring name;
        THROW_IF_FAILED(entry->get_Key(&name));
        THROW_IF_FAILED(entry->get_Value(&result[WindowsGetStringRawBuffer(name.get(), nullptr)]));
        THROW_IF_FAILED(position->MoveNext(&hasMore));
    }
    return result;
}

// Brings what has changed from before to after into object. Without before, everything counts as changed.
void ApplyChanges(IJsonObject* object, IJsonObject* before, IJsonObject* after)
{
    const auto oldEntries = before ? ListEntries(before) : std::map<std::wstring, wil::com_ptr<IJsonValue>>{};
    const auto newEntries = ListEntries(after);
    for (const auto& [name, value] : newEntries)
    {
        const auto old = oldEntries.find(name);
        if (old == oldEntries.end() || ToText(old->second.get()) != ToText(value.get()))
        {
            Write(object, name.c_str(), value.get());
        }
    }
    for (const auto& [name, value] : oldEntries)
    {
        if (!newEntries.contains(name))
        {
            RemoveEntry(object, name.c_str());
        }
    }
    // Numbers have no value while they are at their standard.
    for (const auto& [number, name] : NumberNames)
    {
        if (!before && !newEntries.contains(name))
        {
            RemoveEntry(object, name);
        }
    }
}

// Several windows of Skerry share the file. Without this, one could read it while another one writes.
wil::mutex_release_scope_exit LockFile(wil::unique_mutex& mutex)
{
    mutex.create(L"Local\\Skerry.Settings");
    return mutex.acquire();
}

} // namespace

SettingsStore::SettingsStore(std::filesystem::path file) : m_file{std::move(file)} {}

Result<Settings> SettingsStore::Load() const
{
    wil::unique_mutex mutex;
    const auto lock = LockFile(mutex);
    const Result<wil::com_ptr<IJsonObject>> object = ReadObject(m_file);
    if (!object.HasValue())
    {
        return object.Error();
    }
    Settings settings;
    if (object.Value())
    {
        IJsonObject* const values = object.Value().get();
        settings.language = ReadText(values, LanguageName);
        settings.colorStyle = ReadText(values, ColorStyleName);
        settings.theme = ReadText(values, ThemeName);
        ReadChoice(values, AppearanceName, AppearanceNames, settings.appearance);
        settings.arrangement = ReadArrangement(values);
        settings.folderArrangements = ReadArrangements(values);
        settings.folderLooks = ReadLooks(values);
        settings.openTabs = ReadOpenTabs(values);
        ReadChoice(values, OutsideDropName, OutsideDropNames, settings.outsideDrop);
        settings.hub = ReadHub(values);
        settings.hubPages =
            std::max<size_t>(1, ReadIndex(values, HubPagesName, MostHubPages + 1).value_or(1));
        ReadChoice(values, HubPlacementName, HubPlacementNames, settings.hubPlacement);
        for (const auto& [flag, name] : FlagNames)
        {
            settings.*flag = ReadFlag(values, name).value_or(settings.*flag);
        }
        for (const auto& [number, name] : NumberNames)
        {
            settings.*number = ReadNumber(values, name);
        }
        settings.hiddenMenuEntries = ReadTexts(values, HiddenMenuEntriesName);
        settings.menuOrder = ReadTexts(values, MenuOrderName);
        for (const JsonObject& entry : ReadObjects(values, ForeignMenuEntriesName))
        {
            KnownMenuEntry known{ReadText(entry.get(), IdName), ReadText(entry.get(), FolderNameName),
                                 ReadTexts(entry.get(), TargetsName)};
            if (!known.id.empty() && !known.name.empty())
            {
                settings.foreignMenuEntries.push_back(std::move(known));
            }
        }
        settings.hiddenParts = ReadTexts(values, HiddenPartsName);
        settings.sidebarSections = ReadTexts(values, SidebarSectionsName);
        settings.hiddenCloudFolders = ReadTexts(values, HiddenCloudFoldersName);
        settings.pinnedFolders = ReadFolders(values);
        ReadChoice(values, QuickAccessLayoutName, QuickAccessLayoutNames, settings.quickAccessLayout);
        settings.collapsedSections = ReadTexts(values, CollapsedSectionsName);
        settings.expandedSections = ReadTexts(values, ExpandedSectionsName);
        settings.customDarkColors = ReadColors(values, CustomDarkColorsName);
        settings.customLightColors = ReadColors(values, CustomLightColorsName);
        settings.backgroundImage = ReadText(values, BackgroundImageName);
        ReadChoice(values, BackgroundAreaName, ImageAreaNames, settings.backgroundArea);
    }
    return settings;
}

std::optional<FileError> SettingsStore::Save(const Settings& settings, const Settings* previous) const
{
    wil::unique_mutex mutex;
    const auto lock = LockFile(mutex);
    const Result<wil::com_ptr<IJsonObject>> existing = ReadObject(m_file);
    if (!existing.HasValue() && existing.Error().code != ERROR_FILE_CORRUPT)
    {
        return existing.Error();
    }
    wil::com_ptr<IJsonObject> object;
    if (existing.HasValue())
    {
        object = existing.Value();
    }
    // Nothing can be kept from a damaged file. Load has already reported it.
    if (!object)
    {
        object = CreateObject();
    }
    // In a damaged file, nothing of the previous settings is left.
    const JsonObject before = previous && existing.HasValue() ? CreateEntries(*previous) : nullptr;
    ApplyChanges(object.get(), before.get(), CreateEntries(settings).get());
    const std::string bytes = ToUtf8(ToText(object.query<IJsonValue>().get()));

    if (const HRESULT result = wil::CreateDirectoryDeepNoThrow(m_file.parent_path().c_str()); FAILED(result))
    {
        return FileError::FromHresult(result, m_file);
    }
    const wil::unique_hfile file{
        CreateFileW(m_file.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!file)
    {
        return FileError::FromWin32(GetLastError(), m_file);
    }
    DWORD written = 0;
    // The old content is overwritten and not deleted first, so that the file is never empty in between.
    if (!WriteFile(file.get(), bytes.data(), wil::safe_cast<DWORD>(bytes.size()), &written, nullptr) ||
        !SetEndOfFile(file.get()))
    {
        return FileError::FromWin32(GetLastError(), m_file);
    }
    return std::nullopt;
}

} // namespace skerry
