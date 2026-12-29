#include "Archives/ZipPacking.h"

#include <algorithm>
#include <array>
#include <format>
#include <set>

#include <wil/result.h>

#include "Archives/ByteProgress.h"
#include "Archives/ZipFormat.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/Domain/FileName.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace skerry
{

namespace
{

struct Entry
{
    std::wstring path;
    // In the archive, with slashes.
    std::wstring name;
    slipway::FileItem item;
};

struct Content
{
    std::vector<Entry> entries;
    uint64_t bytes{};
    size_t skippedLinks{};
};

// Empty if the user has cancelled.
std::optional<slipway::Result<Content>> FindContent(const std::vector<std::wstring>& paths,
                                                    const slipway::OperationControl& control)
{
    const slipway::DirectoryReader reader;
    Content content;
    // Grows while it is being read.
    std::vector<Entry>& entries = content.entries;
    std::set<std::wstring, slipway::PathLess> names;
    for (const std::wstring& path : paths)
    {
        auto item = reader.ReadEntry(path);
        if (!item.HasValue())
        {
            return item.Error();
        }
        // Search results can come from different folders and have the same name.
        std::wstring name = item.Value().name;
        const size_t length = slipway::LengthWithoutExtension(name, item.Value().isFolder);
        for (int number = 2; !names.insert(name).second; ++number)
        {
            name = std::format(L"{} ({}){}", item.Value().name.substr(0, length), number,
                               item.Value().name.substr(length));
        }
        entries.push_back({path, std::move(name), item.Value()});
    }
    for (size_t index = 0; index < entries.size(); ++index)
    {
        if (control.IsCancelled())
        {
            return std::nullopt;
        }
        const Entry entry = entries[index];
        content.bytes += entry.item.size;
        if (!entry.item.isFolder)
        {
            continue;
        }
        if (entry.item.isLink)
        {
            ++content.skippedLinks;
            entries.erase(entries.begin() + static_cast<ptrdiff_t>(index--));
            continue;
        }
        const auto folder = slipway::FolderPath::Parse(entry.path);
        if (!folder.HasValue())
        {
            return folder.Error();
        }
        const auto children = reader.Read(folder.Value(), {});
        if (!children->HasValue())
        {
            return children->Error();
        }
        for (const slipway::FileItem& child : children->Value())
        {
            entries.push_back({folder.Value().PathOf(child.name), entry.name + L'/' + child.name, child});
        }
    }
    return content;
}

// Their content is compressed already. Trying it again only takes time.
bool IsCompressed(const std::wstring& name)
{
    constexpr std::array Extensions{L".jpg",  L".jpeg", L".png",  L".gif",  L".webp", L".heic", L".avif",
                                    L".mp4",  L".mkv",  L".mov",  L".webm", L".avi",  L".mp3",  L".m4a",
                                    L".ogg",  L".opus", L".flac", L".zip",  L".7z",   L".rar",  L".gz",
                                    L".xz",   L".zst",  L".jar",  L".apk",  L".docx", L".xlsx", L".pptx",
                                    L".epub", L".cab",  L".msix"};
    return std::ranges::any_of(Extensions,
                               [&](const wchar_t* extension) { return HasExtension(name, extension); });
}

MZ_TIME_T ToZipTime(uint64_t modified)
{
    constexpr uint64_t TicksPerSecond = 10'000'000;
    constexpr int64_t From1601To1970 = 11'644'473'600;
    // The format begins with the year 1980, in local time.
    constexpr int64_t Earliest = 315'619'200;
    return std::max(static_cast<int64_t>(modified / TicksPerSecond) - From1601To1970, Earliest);
}

// The file that miniz is packing at the moment.
struct Source
{
    wil::unique_hfile file;
    uint64_t left{};
    ByteProgress& progress;
    DWORD error{};
};

// miniz stops if it gets more than it has asked for.
constexpr size_t Stop = SIZE_MAX;

size_t ReadSource(void* source, mz_uint64, void* buffer, size_t size) noexcept
{
    auto& self = *static_cast<Source*>(source);
    DWORD read = 0;
    // The file may have grown since it was counted.
    const auto wanted = static_cast<DWORD>(std::min<uint64_t>(size, self.left));
    if (!ReadFile(self.file.get(), buffer, wanted, &read, nullptr))
    {
        self.error = GetLastError();
        return Stop;
    }
    self.left -= read;
    try
    {
        return self.progress.Add(read) ? read : Stop;
    }
    catch (...)
    {
        // Must not pass through miniz.
        LOG_CAUGHT_EXCEPTION();
        self.error = ERROR_UNHANDLED_EXCEPTION;
        return Stop;
    }
}

std::optional<slipway::FileError> AddFile(mz_zip_archive& zip, const Entry& entry, const ZipStream& stream,
                                          ByteProgress& progress)
{
    Source source{.file{CreateFileW(slipway::ToExtendedPath(entry.path).c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)},
                  .left = entry.item.size,
                  .progress = progress};
    if (!source.file)
    {
        return slipway::FileError::FromWin32(GetLastError(), entry.path);
    }
    const MZ_TIME_T time = ToZipTime(entry.item.modified);
    const mz_uint level = IsCompressed(entry.item.name) ? MZ_NO_COMPRESSION : MZ_DEFAULT_LEVEL;
    if (!mz_zip_writer_add_read_buf_callback(
            &zip, slipway::ToUtf8(entry.name).c_str(), ReadSource, &source, entry.item.size, &time, nullptr,
            0, level | MZ_ZIP_FLAG_WRITE_HEADER_SET_SIZE, nullptr, 0, nullptr, 0))
    {
        return source.error != ERROR_SUCCESS ? slipway::FileError::FromWin32(source.error, entry.path)
                                             : stream.Explain(mz_zip_get_last_error(&zip));
    }
    return std::nullopt;
}

std::optional<slipway::FileError> AddFolder(mz_zip_archive& zip, const Entry& entry, const ZipStream& stream)
{
    MZ_TIME_T time = ToZipTime(entry.item.modified);
    if (!mz_zip_writer_add_mem_ex_v2(&zip, slipway::ToUtf8(entry.name + L'/').c_str(), nullptr, 0, nullptr, 0,
                                     MZ_NO_COMPRESSION, 0, 0, &time, nullptr, 0, nullptr, 0))
    {
        return stream.Explain(mz_zip_get_last_error(&zip));
    }
    return std::nullopt;
}

} // namespace

PackedArchive PackZip(const std::vector<std::wstring>& paths, const std::wstring& archive,
                      const slipway::OperationControl& control)
{
    const auto content = FindContent(paths, control);
    if (!content)
    {
        return {.wasCancelled = true};
    }
    if (!content->HasValue())
    {
        return {.error = content->Error()};
    }
    wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(archive).c_str(), GENERIC_READ | GENERIC_WRITE,
                                       0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!file)
    {
        return {.error = slipway::FileError::FromWin32(GetLastError(), archive)};
    }
    ZipStream stream{std::move(file), archive};
    ZipWriter zip;
    zip.m_pWrite = ZipStream::Write;
    zip.m_pRead = ZipStream::Read;
    zip.m_pIO_opaque = &stream;
    if (!mz_zip_writer_init(&zip, 0))
    {
        return {.error = stream.Explain(mz_zip_get_last_error(&zip))};
    }
    const auto& [entries, bytes, skippedLinks] = content->Value();
    PackedArchive result{.skippedLinks = skippedLinks};
    ByteProgress progress{control, bytes, entries.size()};
    for (const Entry& entry : entries)
    {
        result.error =
            entry.item.isFolder ? AddFolder(zip, entry, stream) : AddFile(zip, entry, stream, progress);
        // A cancelled file also looks like an error.
        if (progress.IsCancelled())
        {
            return {.wasCancelled = true};
        }
        if (result.error)
        {
            return result;
        }
        progress.FinishItem();
    }
    if (!mz_zip_writer_finalize_archive(&zip))
    {
        result.error = stream.Explain(mz_zip_get_last_error(&zip));
    }
    return result;
}

} // namespace skerry
