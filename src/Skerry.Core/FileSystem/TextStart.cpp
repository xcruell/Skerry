#include "FileSystem/TextStart.h"

#include <algorithm>
#include <string_view>

#include <Windows.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

namespace
{

constexpr DWORD MostBytes = 64 * 1024;
constexpr std::string_view Utf8Mark{"\xEF\xBB\xBF"};
constexpr std::string_view Utf16Mark{"\xFF\xFE"};

// Empty if the bytes do not fit to the code page.
std::wstring Decode(std::string_view bytes, UINT codePage)
{
    const int size = static_cast<int>(bytes.size());
    const int length = MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, bytes.data(), size, nullptr, 0);
    std::wstring text(static_cast<size_t>(length), L'\0');
    if (length > 0)
    {
        THROW_LAST_ERROR_IF(MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, bytes.data(), size,
                                                text.data(), length) == 0);
    }
    return text;
}

bool IsBinary(std::string_view bytes)
{
    // Tab, line feed, form feed, carriage return and escape also occur in texts.
    constexpr std::string_view Permitted{"\t\n\f\r\x1B"};
    return std::ranges::any_of(bytes, [&](char byte) {
        return static_cast<unsigned char>(byte) < ' ' && Permitted.find(byte) == std::string_view::npos;
    });
}

// The end of the read part may lie in the middle of a letter.
std::string_view WithoutHalfLetter(std::string_view bytes)
{
    constexpr size_t LongestLetter = 4;
    for (size_t back = 1; back <= std::min(LongestLetter, bytes.size()); ++back)
    {
        const auto byte = static_cast<unsigned char>(bytes[bytes.size() - back]);
        if (byte >= 0xC0)
        {
            return bytes.substr(0, bytes.size() - back);
        }
        if (byte < 0x80)
        {
            break;
        }
    }
    return bytes;
}

} // namespace

slipway::Result<std::optional<std::wstring>> ReadTextStart(const std::wstring& path)
{
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!file)
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    std::string content(MostBytes, '\0');
    DWORD read = 0;
    if (!ReadFile(file.get(), content.data(), MostBytes, &read, nullptr))
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    std::string_view bytes = std::string_view{content}.substr(0, read);
    if (bytes.starts_with(Utf16Mark))
    {
        bytes.remove_prefix(Utf16Mark.size());
        std::wstring text(bytes.size() / sizeof(wchar_t), L'\0');
        std::copy_n(bytes.data(), text.size() * sizeof(wchar_t), reinterpret_cast<char*>(text.data()));
        return std::optional{std::move(text)};
    }
    if (bytes.starts_with(Utf8Mark))
    {
        bytes.remove_prefix(Utf8Mark.size());
    }
    if (bytes.empty() || IsBinary(bytes))
    {
        return std::optional<std::wstring>{};
    }
    std::wstring text = Decode(read == MostBytes ? WithoutHalfLetter(bytes) : bytes, CP_UTF8);
    // Older files use the code page of Windows.
    if (text.empty())
    {
        text = Decode(bytes, CP_ACP);
    }
    return text.empty() ? std::optional<std::wstring>{} : std::optional{std::move(text)};
}

} // namespace skerry
