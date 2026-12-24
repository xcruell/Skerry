#include "Json.h"

#include <functional>

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/winrt.h>

#include "Platform/Utf8.h"

namespace skerry
{

using namespace ABI::Windows::Data::Json;
using ABI::Windows::Foundation::Collections::IVector;
using Microsoft::WRL::Wrappers::HStringReference;

namespace
{

bool HasType(IJsonValue* value, JsonValueType expected)
{
    JsonValueType type{};
    THROW_IF_FAILED(value->get_ValueType(&type));
    return type == expected;
}

// Null if there is no entry with this name, or one of another type.
wil::com_ptr<IJsonValue> FindValue(IJsonObject* object, const wchar_t* name, JsonValueType type)
{
    wil::com_ptr<IJsonValue> value;
    const HRESULT result = object->GetNamedValue(HStringReference{name}.Get(), &value);
    if (result == WEB_E_JSON_VALUE_NOT_FOUND)
    {
        return nullptr;
    }
    THROW_IF_FAILED(result);
    return HasType(value.get(), type) ? value : nullptr;
}

std::wstring ToText(IJsonValue* value)
{
    wil::unique_hstring text;
    THROW_IF_FAILED(value->GetString(&text));
    return WindowsGetStringRawBuffer(text.get(), nullptr);
}

// Skips entries of other types.
void ForEachEntry(IJsonObject* object, const wchar_t* name, JsonValueType type,
                  const std::function<void(IJsonValue* entry)>& action)
{
    const auto value = FindValue(object, name, JsonValueType_Array);
    if (!value)
    {
        return;
    }
    wil::com_ptr<IJsonArray> array;
    THROW_IF_FAILED(value->GetArray(&array));
    const auto entries = array.query<IVector<IJsonValue*>>();
    UINT32 count = 0;
    THROW_IF_FAILED(entries->get_Size(&count));
    for (UINT32 index = 0; index < count; ++index)
    {
        wil::com_ptr<IJsonValue> entry;
        THROW_IF_FAILED(entries->GetAt(index, &entry));
        if (HasType(entry.get(), type))
        {
            action(entry.get());
        }
    }
}

} // namespace

JsonObject ParseJsonObject(std::string_view bytes)
{
    const std::optional<std::wstring> text = FromUtf8(bytes);
    if (!text)
    {
        return nullptr;
    }
    const auto parser =
        wil::GetActivationFactory<IJsonObjectStatics>(RuntimeClass_Windows_Data_Json_JsonObject);
    JsonObject object;
    boolean isValid = false;
    THROW_IF_FAILED(parser->TryParse(HStringReference{text->c_str()}.Get(), &object, &isValid));
    return isValid ? object : nullptr;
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

std::optional<bool> ReadFlag(IJsonObject* object, const wchar_t* name)
{
    const auto value = FindValue(object, name, JsonValueType_Boolean);
    if (!value)
    {
        return std::nullopt;
    }
    boolean flag = false;
    THROW_IF_FAILED(value->GetBoolean(&flag));
    return flag != 0;
}

std::vector<std::wstring> ReadTexts(IJsonObject* object, const wchar_t* name)
{
    std::vector<std::wstring> texts;
    ForEachEntry(object, name, JsonValueType_String,
                 [&](IJsonValue* entry) { texts.push_back(ToText(entry)); });
    return texts;
}

JsonObject ReadChild(IJsonObject* object, const wchar_t* name)
{
    JsonObject child;
    if (const auto value = FindValue(object, name, JsonValueType_Object))
    {
        THROW_IF_FAILED(value->GetObject(&child));
    }
    return child;
}

std::vector<JsonObject> ReadObjects(IJsonObject* object, const wchar_t* name)
{
    std::vector<JsonObject> objects;
    ForEachEntry(object, name, JsonValueType_Object,
                 [&](IJsonValue* entry) { THROW_IF_FAILED(entry->GetObject(&objects.emplace_back())); });
    return objects;
}

} // namespace skerry
