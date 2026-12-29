#include "FileSystem/EntryDetails.h"

#include <algorithm>
#include <chrono>
#include <cwctype>

#include <Windows.h>
#include <wil/resource.h>

#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/Platform/Sha256.h"

namespace skerry
{

namespace
{

uint64_t ToTicks(const FILETIME& time)
{
    return ULARGE_INTEGER{.LowPart = time.dwLowDateTime, .HighPart = time.dwHighDateTime}.QuadPart;
}

// Says once in a while that it is time for news.
class Interval
{
public:
    [[nodiscard]] bool HasPassed()
    {
        constexpr std::chrono::milliseconds Pause{150};
        const auto now = std::chrono::steady_clock::now();
        if (now - m_last < Pause)
        {
            return false;
        }
        m_last = now;
        return true;
    }

private:
    std::chrono::steady_clock::time_point m_last{std::chrono::steady_clock::now()};
};

} // namespace

slipway::Result<EntryDetails> ReadDetails(const std::wstring& path)
{
    const auto item = slipway::DirectoryReader{}.ReadEntry(path);
    if (!item.HasValue())
    {
        return item.Error();
    }
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(slipway::ToExtendedPath(path).c_str(), GetFileExInfoStandard, &data))
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    return EntryDetails{item.Value(), ToTicks(data.ftCreationTime), ToTicks(data.ftLastAccessTime)};
}

std::optional<ContentSize> CountContent(const std::vector<std::wstring>& paths, std::stop_token stop,
                                        const std::function<void(const ContentSize&)>& changed)
{
    const slipway::DirectoryReader reader;
    ContentSize size;
    std::vector<std::wstring> folders;
    Interval interval;
    const auto add = [&](const slipway::FileItem& item, const std::wstring& path) {
        if (!item.isFolder)
        {
            ++size.files;
            size.bytes += item.size;
        }
        else if (!item.isLink)
        {
            folders.push_back(path);
        }
    };
    for (const std::wstring& path : paths)
    {
        if (const auto item = reader.ReadEntry(path); item.HasValue())
        {
            add(item.Value(), path);
        }
        else
        {
            ++size.unreadable;
        }
    }
    while (!folders.empty())
    {
        if (interval.HasPassed())
        {
            changed(size);
        }
        const auto folder = slipway::FolderPath::Parse(folders.back());
        folders.pop_back();
        const auto items = folder.HasValue() ? reader.Read(folder.Value(), stop) : std::nullopt;
        if (stop.stop_requested())
        {
            return std::nullopt;
        }
        if (!items || !items->HasValue())
        {
            ++size.unreadable;
            continue;
        }
        for (const slipway::FileItem& item : items->Value())
        {
            size.folders += item.isFolder ? 1 : 0;
            add(item, folder.Value().PathOf(item.name));
        }
    }
    return stop.stop_requested() ? std::nullopt : std::optional{size};
}

std::optional<slipway::Result<std::wstring>> CalculateChecksum(
    const std::wstring& path, std::stop_token stop, const std::function<void(double share)>& changed)
{
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    LARGE_INTEGER size{};
    if (!file || !GetFileSizeEx(file.get(), &size))
    {
        return slipway::FileError::FromWin32(GetLastError(), path);
    }
    slipway::Sha256 checksum;
    Interval interval;
    std::vector<char> buffer(size_t{1} << 20);
    uint64_t done = 0;
    while (!stop.stop_requested())
    {
        DWORD read = 0;
        if (!ReadFile(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr))
        {
            return slipway::FileError::FromWin32(GetLastError(), path);
        }
        if (read == 0)
        {
            return checksum.Finish();
        }
        checksum.Add({buffer.data(), read});
        done += read;
        if (interval.HasPassed() && size.QuadPart > 0)
        {
            changed(std::min(1.0, static_cast<double>(done) / static_cast<double>(size.QuadPart)));
        }
    }
    return std::nullopt;
}

bool IsSameChecksum(std::wstring_view text, std::wstring_view checksum)
{
    // Websites often write "SHA-256: AB CD ..." or "abcd...  file.zip".
    std::wstring digits;
    for (const wchar_t letter : text)
    {
        if (!std::iswspace(letter))
        {
            digits += static_cast<wchar_t>(std::towlower(letter));
        }
    }
    return !checksum.empty() && digits.find(checksum) != std::wstring::npos;
}

} // namespace skerry
