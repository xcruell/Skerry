#include "Archives/ZipUnpacking.h"

#include <algorithm>
#include <array>
#include <map>
#include <set>

#include <wil/result.h>

#include "Archives/ByteProgress.h"
#include "Archives/ZipFormat.h"
#include "Slipway.Core/Domain/FileName.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Operations/TransferPlan.h"

namespace skerry
{

namespace
{

struct Entry
{
    mz_uint index{};
    std::vector<std::wstring> parts;
    bool isFolder{};
    uint64_t size{};
    MZ_TIME_T modified{};
};

slipway::FileError Fail(DWORD code, const std::wstring& path)
{
    return slipway::FileError::FromWin32(code, path);
}

// Checks everything that can be checked before anything is created.
slipway::Result<std::vector<Entry>> ListEntries(mz_zip_archive& zip, const ZipStream& stream,
                                                const std::wstring& archive)
{
    std::vector<Entry> entries;
    for (mz_uint index = 0; index < mz_zip_reader_get_num_files(&zip); ++index)
    {
        mz_zip_archive_file_stat info{};
        if (!mz_zip_reader_file_stat(&zip, index, &info))
        {
            return stream.Explain(mz_zip_get_last_error(&zip));
        }
        if (info.m_is_encrypted)
        {
            return Fail(ERROR_FILE_ENCRYPTED, archive);
        }
        if (!info.m_is_supported)
        {
            return Fail(ERROR_UNSUPPORTED_COMPRESSION, archive);
        }
        // The name above may be cut off.
        std::string name(mz_zip_reader_get_filename(&zip, index, nullptr, 0), '\0');
        mz_zip_reader_get_filename(&zip, index, name.data(), static_cast<mz_uint>(name.size()));
        name.resize(std::min(name.find('\0'), name.size()));
        constexpr mz_uint16 Utf8Flag = 1 << 11;
        const std::wstring text = DecodeZipName(name, WI_IsFlagSet(info.m_bit_flag, Utf8Flag));
        auto parts = SplitZipName(text);
        if (!parts)
        {
            return Fail(ERROR_INVALID_NAME, text);
        }
        if (!parts->empty())
        {
            const bool isFolder = info.m_is_directory || text.ends_with(L'\\');
            entries.push_back(
                {index, *std::move(parts), isFolder, isFolder ? 0 : info.m_uncomp_size, info.m_time});
        }
    }
    return entries;
}

// The mark of files from the internet. Windows and other programs warn because of it.
std::string ReadOrigin(const std::wstring& archive)
{
    const wil::unique_hfile file{CreateFileW(
        (slipway::ToExtendedPath(archive) + L":Zone.Identifier").c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr)};
    // Most files do not have it.
    std::array<char, 4096> content{};
    DWORD size = 0;
    return file && ReadFile(file.get(), content.data(), static_cast<DWORD>(content.size()), &size, nullptr)
               ? std::string{content.data(), size}
               : std::string{};
}

bool CanKeepOrigin(const std::wstring& folder)
{
    DWORD flags = 0;
    std::wstring root{slipway::RootOf(folder)};
    if (!root.ends_with(L'\\'))
    {
        root += L'\\';
    }
    return GetVolumeInformationW(root.c_str(), nullptr, 0, nullptr, nullptr, &flags, nullptr, 0) &&
           WI_IsFlagSet(flags, FILE_NAMED_STREAMS);
}

std::optional<slipway::FileError> WriteOrigin(const std::wstring& path, const std::string& origin)
{
    const wil::unique_hfile file{CreateFileW((slipway::ToExtendedPath(path) + L":Zone.Identifier").c_str(),
                                             GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr)};
    DWORD written = 0;
    if (!file || !WriteFile(file.get(), origin.data(), static_cast<DWORD>(origin.size()), &written, nullptr))
    {
        return Fail(GetLastError(), path);
    }
    return std::nullopt;
}

// The file that miniz is unpacking at the moment.
struct Target
{
    wil::unique_hfile file;
    ByteProgress& progress;
    DWORD error{};
};

size_t WriteTarget(void* target, mz_uint64, const void* buffer, size_t size) noexcept
{
    auto& self = *static_cast<Target*>(target);
    DWORD written = 0;
    if (!WriteFile(self.file.get(), buffer, static_cast<DWORD>(size), &written, nullptr))
    {
        self.error = GetLastError();
        return 0;
    }
    try
    {
        return self.progress.Add(written) ? written : 0;
    }
    catch (...)
    {
        // Must not pass through miniz.
        LOG_CAUGHT_EXCEPTION();
        self.error = ERROR_UNHANDLED_EXCEPTION;
        return 0;
    }
}

FILETIME ToFileTime(MZ_TIME_T time)
{
    constexpr int64_t TicksPerSecond = 10'000'000;
    constexpr int64_t From1601To1970 = 11'644'473'600;
    const ULARGE_INTEGER ticks{.QuadPart = static_cast<uint64_t>((time + From1601To1970) * TicksPerSecond)};
    return {ticks.LowPart, ticks.HighPart};
}

class Unpacking
{
public:
    Unpacking(mz_zip_archive& zip, const ZipStream& stream, std::wstring folder, std::string origin,
              ByteProgress progress)
        : m_zip{zip}, m_stream{stream}, m_folder{std::move(folder)}, m_origin{std::move(origin)},
          m_progress{progress}
    {
    }

    // Goes on until all entries exist.
    void Run(const std::vector<Entry>& entries, UnpackedArchive& result)
    {
        for (const Entry& entry : entries)
        {
            result.error = entry.isFolder ? CreateFolders(entry.parts, entry.parts.size()) : Unpack(entry);
            if (m_progress.IsCancelled())
            {
                result.wasCancelled = true;
                result.error.reset();
            }
            if (result.wasCancelled || result.error)
            {
                return;
            }
            m_progress.FinishItem();
        }
    }

private:
    [[nodiscard]] std::wstring PathOf(const std::vector<std::wstring>& parts, size_t count) const
    {
        std::wstring path = m_folder;
        for (size_t index = 0; index < count; ++index)
        {
            path = slipway::JoinPath(path, parts[index]);
        }
        return path;
    }

    [[nodiscard]] std::optional<slipway::FileError> CreateFolders(const std::vector<std::wstring>& parts,
                                                                  size_t count)
    {
        for (size_t length = 1; length <= count; ++length)
        {
            const std::wstring path = PathOf(parts, length);
            if (!m_folders.insert(path).second)
            {
                continue;
            }
            if (!CreateDirectoryW(slipway::ToExtendedPath(path).c_str(), nullptr))
            {
                return Fail(GetLastError(), path);
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<slipway::FileError> Unpack(const Entry& entry)
    {
        const size_t folders = entry.parts.size() - 1;
        if (auto error = CreateFolders(entry.parts, folders))
        {
            return error;
        }
        const std::wstring folder = PathOf(entry.parts, folders);
        std::wstring path = slipway::JoinPath(folder, entry.parts.back());
        // Other systems know "a.txt" and "A.txt" as two files.
        if (slipway::PathExists(path))
        {
            path = slipway::JoinPath(folder, slipway::FindFreeName(folder, entry.parts.back(), false, {}));
        }
        Target target{.file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                                        nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)},
                      .progress = m_progress};
        if (!target.file)
        {
            return Fail(GetLastError(), path);
        }
        if (!mz_zip_reader_extract_to_callback(&m_zip, entry.index, WriteTarget, &target, 0))
        {
            const mz_zip_error error = mz_zip_get_last_error(&m_zip);
            return target.error != ERROR_SUCCESS ? Fail(target.error, path) : m_stream.Explain(error);
        }
        if (!m_origin.empty())
        {
            if (auto error = WriteOrigin(path, m_origin))
            {
                return error;
            }
        }
        const FILETIME modified = ToFileTime(entry.modified);
        if (entry.modified > 0 && !SetFileTime(target.file.get(), nullptr, nullptr, &modified))
        {
            return Fail(GetLastError(), path);
        }
        return std::nullopt;
    }

    mz_zip_archive& m_zip;
    const ZipStream& m_stream;
    std::wstring m_folder;
    std::string m_origin;
    ByteProgress m_progress;
    std::set<std::wstring, slipway::PathLess> m_folders;
};

std::wstring FreeNameFor(const std::wstring& folder, const std::wstring& name, bool isFolder)
{
    return slipway::PathExists(slipway::JoinPath(folder, name))
               ? slipway::FindFreeName(folder, name, isFolder, {})
               : name;
}

// Everything goes into one entry of the folder, whose name is still free. Returns that name.
std::wstring ChooseRoot(std::vector<Entry>& entries, const std::wstring& archive, const std::wstring& folder)
{
    const std::wstring first = entries.empty() ? std::wstring{} : entries.front().parts.front();
    const bool hasOneRoot = !entries.empty() && std::ranges::all_of(entries, [&](const Entry& entry) {
        return slipway::IsSamePath(entry.parts.front(), first);
    });
    // Two files whose names differ only in upper and lower case still need a folder.
    const bool isOneFile =
        entries.size() == 1 && !entries.front().isFolder && entries.front().parts.size() == 1;
    const bool isOneFolder = hasOneRoot && std::ranges::all_of(entries, [](const Entry& entry) {
                                 return entry.isFolder || entry.parts.size() > 1;
                             });
    if (isOneFile || isOneFolder)
    {
        const std::wstring root = FreeNameFor(folder, first, isOneFolder);
        for (Entry& entry : entries)
        {
            entry.parts.front() = root;
        }
        return root;
    }
    const std::wstring name = slipway::NameIn(archive);
    const std::wstring root =
        FreeNameFor(folder, name.substr(0, slipway::LengthWithoutExtension(name, false)), true);
    for (Entry& entry : entries)
    {
        entry.parts.insert(entry.parts.begin(), root);
    }
    return root;
}

} // namespace

UnpackedArchive UnpackZip(const std::wstring& archive, const std::wstring& folder,
                          const slipway::OperationControl& control)
{
    wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(archive).c_str(), GENERIC_READ,
                                       FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0,
                                       nullptr)};
    if (!file)
    {
        return {.error = Fail(GetLastError(), archive)};
    }
    ZipStream stream{std::move(file), archive};
    const auto size = stream.Size();
    if (!size.HasValue())
    {
        return {.error = size.Error()};
    }
    ZipReader zip;
    zip.m_pRead = ZipStream::Read;
    zip.m_pIO_opaque = &stream;
    if (!mz_zip_reader_init(&zip, size.Value(), MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY))
    {
        return {.error = stream.Explain(mz_zip_get_last_error(&zip))};
    }
    auto list = ListEntries(zip, stream, archive);
    if (!list.HasValue())
    {
        return {.error = list.Error()};
    }
    std::vector<Entry> entries = std::move(list).Value();
    uint64_t bytes = 0;
    for (const Entry& entry : entries)
    {
        bytes += entry.size;
    }
    ULARGE_INTEGER free{};
    if (!GetDiskFreeSpaceExW(slipway::ToExtendedPath(folder).c_str(), &free, nullptr, nullptr))
    {
        return {.error = Fail(GetLastError(), folder)};
    }
    if (bytes > free.QuadPart)
    {
        return {.error = Fail(ERROR_DISK_FULL, archive)};
    }
    UnpackedArchive result{.created = slipway::JoinPath(folder, ChooseRoot(entries, archive, folder))};
    if (entries.empty())
    {
        // An empty archive becomes an empty folder.
        entries.push_back({.parts = {slipway::NameIn(result.created)}, .isFolder = true});
    }
    Unpacking{zip, stream, folder, CanKeepOrigin(folder) ? ReadOrigin(archive) : std::string{},
              ByteProgress{control, bytes, entries.size()}}
        .Run(entries, result);
    if (!slipway::PathExists(result.created))
    {
        result.created.clear();
    }
    return result;
}

} // namespace skerry
