#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <Windows.h>
#include <windows.data.json.h>
#include <wil/com.h>

namespace skerry
{

using JsonObject = wil::com_ptr<ABI::Windows::Data::Json::IJsonObject>;

// Null if the bytes are not a JSON object in UTF-8. Call only on a thread with COM, like everything here.
[[nodiscard]] JsonObject ParseJsonObject(std::string_view bytes);

// These treat an entry of another type as missing.
[[nodiscard]] std::wstring ReadText(ABI::Windows::Data::Json::IJsonObject* object, const wchar_t* name);
[[nodiscard]] std::optional<double> ReadNumber(ABI::Windows::Data::Json::IJsonObject* object,
                                               const wchar_t* name);
[[nodiscard]] std::optional<bool> ReadFlag(ABI::Windows::Data::Json::IJsonObject* object,
                                           const wchar_t* name);
[[nodiscard]] std::vector<std::wstring> ReadTexts(ABI::Windows::Data::Json::IJsonObject* object,
                                                  const wchar_t* name);
// Null if it is missing.
[[nodiscard]] JsonObject ReadChild(ABI::Windows::Data::Json::IJsonObject* object, const wchar_t* name);
[[nodiscard]] std::vector<JsonObject> ReadObjects(ABI::Windows::Data::Json::IJsonObject* object,
                                                  const wchar_t* name);

} // namespace skerry
