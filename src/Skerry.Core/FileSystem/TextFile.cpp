#include "FileSystem/TextFile.h"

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

constexpr DWORD StartBytes = 64 * 1024;
constexpr DWORD ChunkBytes = 1024 * 1024;
constexpr std::string_view Utf8Mark{"\xEF\xBB\xBF"};
constexpr std::string_view Utf16Mark{"\xFF\xFE"};

enum class TextEncoding
{
    Utf8,
    Utf16,
    // The code page of Windows, which older files use.
    System,
};

std::wstring Decode(std::string_view bytes, UINT codePage, DWORD flags)
{
    const int size = static_cast<int>(bytes.size());
    const int length = MultiByteToWideChar(codePage, flags, bytes.data(), size, nullptr, 0);
    std::wstring text(static_cast<size_t>(length), L'\0');
    if (length > 0)
    {
        THROW_LAST_ERROR_IF(MultiByteToWideChar(codePage, flags, bytes.data(), size, text.data(), length) ==
                            0);
    }
    return text;
}

// Letters that do not fit become replacement characters.
std::wstring Decode(std::string_view bytes, TextEncoding encoding)
{
    if (encoding == TextEncoding::Utf16)
    {
        std::wstring text(bytes.size() / sizeof(wchar_t), L'\0');
        std::copy_n(bytes.data(), text.size() * sizeof(wchar_t), reinterpret_cast<char*>(text.data()));
        return text;
    }
    return Decode(bytes, encoding == TextEncoding::Utf8 ? CP_UTF8 : CP_ACP, 0);
}

bool IsBinary(std::string_view bytes)
{
    // Tab, line feed, form feed, carriage return and escape also occur in texts.
    constexpr std::string_view Permitted{"\t\n\f\r\x1B"};
    return std::ranges::any_of(bytes, [&](char byte) {
        return static_cast<unsigned char>(byte) < ' ' && Permitted.find(byte) == std::string_view::npos;
    });
}

// The end of a part may lie in the middle of a letter.
std::string_view WithoutHalfLetter(std::string_view bytes, TextEncoding encoding)
{
    if (encoding == TextEncoding::Utf16)
    {
        return bytes.substr(0, bytes.size() - bytes.size() % sizeof(wchar_t));
    }
    if (encoding == TextEncoding::System)
    {
        return bytes;
    }
    constexpr size_t LongestLetter = 4;
    for (size_t back = 1; back <= std::min(LongestLetter, bytes.size()); ++back)
    {
        const auto byte = static_cast<unsigned char>(bytes[bytes.size() - back]);
        if (byte >= 0xC0)
        {
            const size_t length = byte >= 0xF0 ? 4 : byte >= 0xE0 ? 3 : 2;
            return back < length ? bytes.substr(0, bytes.size() - back) : bytes;
        }
        if (byte < 0x80)
        {
            break;
        }
    }
    return bytes;
}

// Removes the mark at the start of the file, if there is one. Empty if the file does not contain text.
std::optional<TextEncoding> TakeEncoding(std::string_view& start, bool isWholeFile)
{
    if (start.starts_with(Utf16Mark))
    {
        start.remove_prefix(Utf16Mark.size());
        return TextEncoding::Utf16;
    }
    if (start.starts_with(Utf8Mark))
    {
        start.remove_prefix(Utf8Mark.size());
    }
    if (start.empty() || IsBinary(start))
    {
        return std::nullopt;
    }
    const std::string_view letters = isWholeFile ? start : WithoutHalfLetter(start, TextEncoding::Utf8);
    return Decode(letters, CP_UTF8, MB_ERR_INVALID_CHARS).empty() ? TextEncoding::System : TextEncoding::Utf8;
}

wil::unique_hfile OpenForReading(const std::wstring& path)
{
    return wil::unique_hfile{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
}

void MakeLowerCase(std::wstring& text)
{
    CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
}

} // namespace

slipway::Result<std::optional<std::wstring>> ReadTextStart(const std::wstring& path)
{
    const wil::unique_hfile file = OpenForReading(path);
    if (!file)
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    std::string content(StartBytes, '\0');
    DWORD read = 0;
    if (!ReadFile(file.get(), content.data(), StartBytes, &read, nullptr))
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    std::string_view bytes = std::string_view{content}.substr(0, read);
    const auto encoding = TakeEncoding(bytes, read < StartBytes);
    return encoding ? std::optional{Decode(WithoutHalfLetter(bytes, *encoding), *encoding)} : std::nullopt;
}

slipway::Result<bool> ContainsText(const std::wstring& path, const std::wstring& phrase,
                                   const std::stop_token& stop)
{
    const wil::unique_hfile file = OpenForReading(path);
    if (!file)
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    std::wstring wanted = phrase;
    MakeLowerCase(wanted);
    std::optional<TextEncoding> encoding;
    std::string buffer(ChunkBytes, '\0');
    // The start of a letter that continues in the next part.
    size_t keptBytes = 0;
    // The end of the last part, because the phrase may lie across both.
    std::wstring text;
    // The first part is small, because it already tells whether this is a text at all.
    DWORD wantedBytes = StartBytes;
    while (!stop.stop_requested())
    {
        DWORD read = 0;
        if (!ReadFile(file.get(), buffer.data() + keptBytes, wantedBytes - static_cast<DWORD>(keptBytes),
                      &read, nullptr))
        {
            return slipway::FileError::FromWin32(GetLastError(), path);
        }
        if (read == 0)
        {
            return false;
        }
        std::string_view bytes = std::string_view{buffer}.substr(0, keptBytes + read);
        if (!encoding)
        {
            encoding = TakeEncoding(bytes, read < StartBytes);
            if (!encoding)
            {
                return false;
            }
        }
        const std::string_view letters = WithoutHalfLetter(bytes, *encoding);
        text += Decode(letters, *encoding);
        MakeLowerCase(text);
        if (text.find(wanted) != std::wstring::npos)
        {
            return true;
        }
        text.erase(0, text.size() - std::min(text.size(), wanted.size() - 1));
        const std::string rest{bytes.substr(letters.size())};
        std::ranges::copy(rest, buffer.begin());
        keptBytes = rest.size();
        wantedBytes = ChunkBytes;
    }
    return false;
}

} // namespace skerry
