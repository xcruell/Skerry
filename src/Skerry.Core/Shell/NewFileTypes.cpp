#include "NewFileTypes.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <set>
#include <string_view>

#include <Windows.h>
#include <ShlObj.h>
#include <shlwapi.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* TextFile = L".txt";
// Shortcuts have a command of their own. Briefcases do not exist any more.
constexpr std::wstring_view Skipped[]{L".lnk", L".bfc", L".library-ms", L".contact"};

std::wstring ReadText(HKEY key, const wchar_t* name)
{
    DWORD size = 0;
    // Most of the values do not exist, or are of another type.
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS)
    {
        return {};
    }
    std::wstring text(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, text.data(), &size) != ERROR_SUCCESS)
    {
        return {};
    }
    text.resize(wcsnlen(text.data(), text.size()));
    return text;
}

// Programs often register templates that they do not install.
std::wstring FindTemplate(const std::wstring& file)
{
    if (file.empty())
    {
        return {};
    }
    std::error_code error;
    const std::filesystem::path path{file};
    if (path.is_absolute())
    {
        return std::filesystem::is_regular_file(path, error) ? file : std::wstring{};
    }
    std::vector<std::filesystem::path> folders;
    for (const KNOWNFOLDERID& id : {FOLDERID_Templates, FOLDERID_CommonTemplates})
    {
        wil::unique_cotaskmem_string folder;
        if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &folder)))
        {
            folders.emplace_back(folder.get());
        }
    }
    std::wstring windows;
    THROW_IF_FAILED(wil::GetWindowsDirectoryW(windows));
    folders.push_back(std::filesystem::path{windows} / L"ShellNew");
    for (const auto& folder : folders)
    {
        if (std::filesystem::is_regular_file(folder / path, error))
        {
            return (folder / path).wstring();
        }
    }
    return {};
}

std::optional<std::vector<uint8_t>> ReadContent(HKEY key)
{
    DWORD type = 0;
    DWORD size = 0;
    if (RegGetValueW(key, nullptr, L"Data", RRF_RT_ANY, &type, nullptr, &size) != ERROR_SUCCESS)
    {
        return std::nullopt;
    }
    if (type == REG_SZ)
    {
        // Such as "{\rtf1}".
        const std::string text = slipway::ToUtf8(ReadText(key, L"Data"));
        return std::vector<uint8_t>{text.begin(), text.end()};
    }
    std::vector<uint8_t> content(size);
    if (RegGetValueW(key, nullptr, L"Data", RRF_RT_REG_BINARY, nullptr, content.data(), &size) !=
        ERROR_SUCCESS)
    {
        return std::nullopt;
    }
    content.resize(size);
    return content;
}

std::wstring NameOf(HKEY key, const std::wstring& extension)
{
    const std::wstring name = key ? ReadText(key, L"ItemName") : std::wstring{};
    std::array<wchar_t, 256> text{};
    // Mostly a reference to a text in a program file, in the language of the user.
    if (name.starts_with(L'@') &&
        SUCCEEDED(SHLoadIndirectString(name.c_str(), text.data(), static_cast<UINT>(text.size()), nullptr)))
    {
        return text.data();
    }
    return DescribeType({.name = extension.substr(1) + extension});
}

std::optional<slipway::NewFileType> ReadType(HKEY key, const std::wstring& extension)
{
    slipway::NewFileType type{.extension = extension,
                              .name = {},
                              .templateFile = FindTemplate(ReadText(key, L"FileName")),
                              .content = {}};
    if (type.templateFile.empty())
    {
        if (auto content = ReadContent(key))
        {
            type.content = std::move(*content);
        }
        else if (RegGetValueW(key, nullptr, L"NullFile", RRF_RT_ANY, nullptr, nullptr, nullptr) !=
                 ERROR_SUCCESS)
        {
            return std::nullopt;
        }
    }
    type.name = NameOf(key, extension);
    return type;
}

// A program registers either the extension itself, or its own type below it.
std::optional<slipway::NewFileType> FindType(const std::wstring& extension)
{
    wil::unique_hkey key;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, extension.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS)
    {
        return std::nullopt;
    }
    std::vector<std::wstring> paths;
    if (const std::wstring type = ReadText(key.get(), nullptr); !type.empty())
    {
        paths.push_back(type + L"\\ShellNew");
    }
    paths.emplace_back(L"ShellNew");
    for (const std::wstring& path : paths)
    {
        wil::unique_hkey entry;
        if (RegOpenKeyExW(key.get(), path.c_str(), 0, KEY_READ, &entry) == ERROR_SUCCESS)
        {
            if (auto type = ReadType(entry.get(), extension))
            {
                return type;
            }
        }
    }
    return std::nullopt;
}

// HKEY_CLASSES_ROOT contains both places together, but going through all of its keys takes a minute.
std::set<std::wstring> FindExtensions()
{
    std::set<std::wstring> extensions;
    for (const HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER})
    {
        wil::unique_hkey classes;
        THROW_IF_WIN32_ERROR(RegOpenKeyExW(root, L"Software\\Classes", 0, KEY_READ, &classes));
        LSTATUS result = ERROR_SUCCESS;
        for (DWORD index = 0; result == ERROR_SUCCESS; ++index)
        {
            // The longest name that a key can have.
            std::array<wchar_t, 256> name{};
            auto length = static_cast<DWORD>(name.size());
            result =
                RegEnumKeyExW(classes.get(), index, name.data(), &length, nullptr, nullptr, nullptr, nullptr);
            if (result == ERROR_SUCCESS && name[0] == L'.')
            {
                CharLowerW(name.data());
                extensions.insert(name.data());
            }
        }
        THROW_HR_IF(HRESULT_FROM_WIN32(result), result != ERROR_NO_MORE_ITEMS);
    }
    return extensions;
}

} // namespace

std::vector<slipway::NewFileType> ReadNewFileTypes()
{
    std::vector<slipway::NewFileType> types;
    for (const std::wstring& extension : FindExtensions())
    {
        if (std::ranges::find(Skipped, extension) == std::end(Skipped) && extension != TextFile)
        {
            if (auto type = FindType(extension))
            {
                types.push_back(std::move(*type));
            }
        }
    }
    std::ranges::sort(types, [](const slipway::NewFileType& left, const slipway::NewFileType& right) {
        return StrCmpLogicalW(left.name.c_str(), right.name.c_str()) < 0;
    });
    types.insert(types.begin(), {.extension = TextFile, .name = NameOf(nullptr, TextFile)});
    return types;
}

} // namespace skerry
