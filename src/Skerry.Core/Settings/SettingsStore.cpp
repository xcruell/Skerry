#include "SettingsStore.h"

#include <Windows.h>
#include <roapi.h>
#include <windows.data.json.h>
#include <wrl/wrappers/corewrappers.h>
#include <wil/com.h>
#include <wil/filesystem.h>
#include <wil/result.h>
#include <wil/safecast.h>
#include <wil/winrt.h>

#include "Platform/Utf8.h"

namespace skerry
{

namespace
{

using namespace ABI::Windows::Data::Json;
using ABI::Windows::Foundation::Collections::IVector;
using Microsoft::WRL::Wrappers::HStringReference;

constexpr const wchar_t* ColorStyleName = L"colorStyle";
constexpr const wchar_t* AppearanceName = L"appearance";
constexpr const wchar_t* ViewModeName = L"viewMode";
constexpr const wchar_t* TileSizeName = L"tileSize";
constexpr const wchar_t* ScrollSpeedName = L"scrollSpeed";
constexpr const wchar_t* HiddenMenuEntriesName = L"hiddenMenuEntries";
constexpr const wchar_t* PinnedFolderOrderName = L"pinnedFolderOrder";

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

    const std::optional<std::wstring> text = FromUtf8(bytes);
    if (text)
    {
        const auto parser =
            wil::GetActivationFactory<IJsonObjectStatics>(RuntimeClass_Windows_Data_Json_JsonObject);
        wil::com_ptr<IJsonObject> object;
        boolean isValid = false;
        THROW_IF_FAILED(parser->TryParse(HStringReference{text->c_str()}.Get(), &object, &isValid));
        if (isValid)
        {
            return object;
        }
    }
    return FileError::FromWin32(ERROR_FILE_CORRUPT, path);
}

// Null if there is no entry with this name, or one of another type.
wil::com_ptr<IJsonValue> FindValue(IJsonObject* object, const wchar_t* name, JsonValueType expectedType)
{
    wil::com_ptr<IJsonValue> value;
    const HRESULT result = object->GetNamedValue(HStringReference{name}.Get(), &value);
    if (result == WEB_E_JSON_VALUE_NOT_FOUND)
    {
        return nullptr;
    }
    THROW_IF_FAILED(result);
    JsonValueType type{};
    THROW_IF_FAILED(value->get_ValueType(&type));
    return type == expectedType ? value : nullptr;
}

std::wstring ToText(IJsonValue* value)
{
    wil::unique_hstring text;
    THROW_IF_FAILED(value->GetString(&text));
    return WindowsGetStringRawBuffer(text.get(), nullptr);
}

std::wstring ReadText(IJsonObject* object, const wchar_t* name)
{
    const auto value = FindValue(object, name, JsonValueType_String);
    return value ? ToText(value.get()) : std::wstring{};
}

std::optional<double> ReadNumber(IJsonObject* object, const wchar_t* name)
{
    const auto value = FindValue(object, name, JsonValueType_Number);
    if (!value)
    {
        return std::nullopt;
    }
    double number = 0;
    THROW_IF_FAILED(value->GetNumber(&number));
    return number;
}

std::vector<std::wstring> ReadTexts(IJsonObject* object, const wchar_t* name)
{
    std::vector<std::wstring> texts;
    if (const auto value = FindValue(object, name, JsonValueType_Array))
    {
        wil::com_ptr<IJsonArray> array;
        THROW_IF_FAILED(value->GetArray(&array));
        const auto entries = array.query<IVector<IJsonValue*>>();
        UINT32 count = 0;
        THROW_IF_FAILED(entries->get_Size(&count));
        for (UINT32 index = 0; index < count; ++index)
        {
            wil::com_ptr<IJsonValue> entry;
            THROW_IF_FAILED(entries->GetAt(index, &entry));
            JsonValueType type{};
            THROW_IF_FAILED(entry->get_ValueType(&type));
            if (type == JsonValueType_String)
            {
                texts.push_back(ToText(entry.get()));
            }
        }
    }
    return texts;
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
        settings.colorStyle = ReadText(values, ColorStyleName);
        ReadChoice(values, AppearanceName, AppearanceNames, settings.appearance);
        ReadChoice(values, ViewModeName, ViewModeNames, settings.viewMode);
        settings.tileSize = ReadNumber(values, TileSizeName);
        settings.scrollSpeed = ReadNumber(values, ScrollSpeedName);
        settings.hiddenMenuEntries = ReadTexts(values, HiddenMenuEntriesName);
        settings.pinnedFolderOrder = ReadTexts(values, PinnedFolderOrderName);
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
        object = wil::ActivateInstance<IJsonObject>(RuntimeClass_Windows_Data_Json_JsonObject);
    }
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
    WriteTexts(object.get(), PinnedFolderOrderName, settings.pinnedFolderOrder);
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
