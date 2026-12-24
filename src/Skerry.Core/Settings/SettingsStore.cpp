#include "SettingsStore.h"

#include <format>

#include <Windows.h>
#include <roapi.h>
#include <windows.data.json.h>
#include <wrl/wrappers/corewrappers.h>
#include <wil/com.h>
#include <wil/filesystem.h>
#include <wil/result.h>
#include <wil/safecast.h>
#include <wil/winrt.h>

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
constexpr const wchar_t* AppearanceName = L"appearance";
constexpr const wchar_t* ViewModeName = L"viewMode";
constexpr const wchar_t* TileSizeName = L"tileSize";
constexpr const wchar_t* ScrollSpeedName = L"scrollSpeed";
constexpr const wchar_t* HiddenMenuEntriesName = L"hiddenMenuEntries";
constexpr const wchar_t* PinnedFoldersName = L"pinnedFolders";
constexpr const wchar_t* FolderNameName = L"name";
constexpr const wchar_t* FolderPathName = L"path";
constexpr const wchar_t* QuickAccessLayoutName = L"quickAccessLayout";
constexpr const wchar_t* CollapsedSectionsName = L"collapsedSections";
constexpr const wchar_t* CustomDarkColorsName = L"customDarkColors";
constexpr const wchar_t* CustomLightColorsName = L"customLightColors";

constexpr std::pair<uint32_t CustomColors::*, const wchar_t*> CustomColorNames[]{
    {&CustomColors::primary, L"primary"},
    {&CustomColors::secondary, L"secondary"},
    {&CustomColors::text, L"text"},
    {&CustomColors::subtext, L"subtext"},
};
constexpr std::pair<QuickAccessLayout, const wchar_t*> QuickAccessLayoutNames[]{
    {QuickAccessLayout::SmallTiles, L"smallTiles"}, {QuickAccessLayout::Tiles, L"tiles"},
    {QuickAccessLayout::LargeTiles, L"largeTiles"}, {QuickAccessLayout::List, L"list"},
    {QuickAccessLayout::Icons, L"icons"},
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

// Empty if the list was never saved. An empty list is a choice of the user.
std::optional<std::vector<PinnedFolder>> ReadFolders(IJsonObject* object)
{
    boolean exists = false;
    wil::com_ptr<IMap<HSTRING, IJsonValue*>> entries;
    THROW_IF_FAILED(object->QueryInterface(IID_PPV_ARGS(&entries)));
    THROW_IF_FAILED(entries->HasKey(HStringReference{PinnedFoldersName}.Get(), &exists));
    if (!exists)
    {
        return std::nullopt;
    }
    std::vector<PinnedFolder> folders;
    for (const JsonObject& entry : ReadObjects(object, PinnedFoldersName))
    {
        PinnedFolder folder{ReadText(entry.get(), FolderNameName), ReadText(entry.get(), FolderPathName)};
        if (!folder.path.empty())
        {
            folders.push_back(std::move(folder));
        }
    }
    return folders;
}

void WriteFolders(IJsonObject* object, const std::vector<PinnedFolder>& folders)
{
    const auto array = wil::ActivateInstance<IJsonArray>(RuntimeClass_Windows_Data_Json_JsonArray);
    const auto entries = array.query<IVector<IJsonValue*>>();
    for (const PinnedFolder& folder : folders)
    {
        const JsonObject entry = CreateObject();
        Write(entry.get(), FolderNameName, CreateText(folder.name.c_str()).get());
        Write(entry.get(), FolderPathName, CreateText(folder.path.c_str()).get());
        THROW_IF_FAILED(entries->Append(entry.query<IJsonValue>().get()));
    }
    Write(object, PinnedFoldersName, array.query<IJsonValue>().get());
}

// Empty if one of the colors is missing or not written like #3A9BF5.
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
        const std::wstring text = ReadText(entry.get(), colorName);
        if (text.size() != 7 || text.front() != L'#' ||
            text.find_first_not_of(L"0123456789abcdefABCDEF", 1) != std::wstring::npos)
        {
            return std::nullopt;
        }
        colors.*color = std::stoul(text.substr(1), nullptr, 16);
    }
    return colors;
}

void WriteColors(IJsonObject* object, const wchar_t* name, const CustomColors& colors)
{
    const JsonObject entry = CreateObject();
    for (const auto& [color, colorName] : CustomColorNames)
    {
        Write(entry.get(), colorName, CreateText(std::format(L"#{:06X}", colors.*color).c_str()).get());
    }
    Write(object, name, entry.query<IJsonValue>().get());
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

} // namespace

SettingsStore::SettingsStore(std::filesystem::path file) : m_file{std::move(file)} {}

Result<Settings> SettingsStore::Load() const
{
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
        ReadChoice(values, AppearanceName, AppearanceNames, settings.appearance);
        ReadChoice(values, ViewModeName, ViewModeNames, settings.viewMode);
        settings.tileSize = ReadNumber(values, TileSizeName);
        settings.scrollSpeed = ReadNumber(values, ScrollSpeedName);
        settings.hiddenMenuEntries = ReadTexts(values, HiddenMenuEntriesName);
        settings.pinnedFolders = ReadFolders(values);
        ReadChoice(values, QuickAccessLayoutName, QuickAccessLayoutNames, settings.quickAccessLayout);
        settings.collapsedSections = ReadTexts(values, CollapsedSectionsName);
        settings.customDarkColors = ReadColors(values, CustomDarkColorsName);
        settings.customLightColors = ReadColors(values, CustomLightColorsName);
    }
    return settings;
}

std::optional<FileError> SettingsStore::Save(const Settings& settings) const
{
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
    Write(object.get(), LanguageName, CreateText(settings.language.c_str()).get());
    Write(object.get(), ColorStyleName, CreateText(settings.colorStyle.c_str()).get());
    WriteChoice(object.get(), AppearanceName, AppearanceNames, settings.appearance);
    WriteChoice(object.get(), ViewModeName, ViewModeNames, settings.viewMode);
    if (settings.tileSize)
    {
        WriteNumber(object.get(), TileSizeName, *settings.tileSize);
    }
    if (settings.scrollSpeed)
    {
        WriteNumber(object.get(), ScrollSpeedName, *settings.scrollSpeed);
    }
    WriteTexts(object.get(), HiddenMenuEntriesName, settings.hiddenMenuEntries);
    if (settings.pinnedFolders)
    {
        WriteFolders(object.get(), *settings.pinnedFolders);
    }
    WriteChoice(object.get(), QuickAccessLayoutName, QuickAccessLayoutNames, settings.quickAccessLayout);
    WriteTexts(object.get(), CollapsedSectionsName, settings.collapsedSections);
    if (settings.customDarkColors)
    {
        WriteColors(object.get(), CustomDarkColorsName, *settings.customDarkColors);
    }
    if (settings.customLightColors)
    {
        WriteColors(object.get(), CustomLightColorsName, *settings.customLightColors);
    }
    wil::unique_hstring text;
    THROW_IF_FAILED(object.query<IJsonValue>()->Stringify(&text));
    const std::string bytes = ToUtf8(WindowsGetStringRawBuffer(text.get(), nullptr));

    if (const HRESULT result = wil::CreateDirectoryDeepNoThrow(m_file.parent_path().c_str()); FAILED(result))
    {
        return FileError::FromHresult(result, m_file);
    }
    const wil::unique_hfile file{CreateFileW(m_file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                             FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!file)
    {
        return FileError::FromWin32(GetLastError(), m_file);
    }
    DWORD written = 0;
    if (!WriteFile(file.get(), bytes.data(), wil::safe_cast<DWORD>(bytes.size()), &written, nullptr))
    {
        return FileError::FromWin32(GetLastError(), m_file);
    }
    return std::nullopt;
}

} // namespace skerry
